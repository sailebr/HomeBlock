#pragma once
static bool maintenanceAuth(){if(!requireAuth())return false;if(!originOk()){server.send(403,"application/json","{\"ok\":false,\"msg\":\"Origem invalida\"}");return false;}return true;}
static bool uploadAuth(){return mode==MODE_RUNNING&&lanPeer(server.client().remoteIP())&&originOk()&&cfgPassWeb.length()>=16&&server.authenticate(cfgUser.c_str(),cfgPassWeb.c_str())&&!(authFailures>=5&&millis()-lastAuthFail<30000UL);}
static void result(bool ok,const String &msg){server.send(ok?200:400,"application/json","{\"ok\":"+String(ok?"true":"false")+",\"msg\":"+jsonString(msg)+"}");}
static String allowJson(){
  String j="[";for(int i=0;i<allowCount;i++){if(i)j+=",";j+=jsonString(allowArr[i]);}return j+"]";
}
static void changeAllow(bool add){
  if(!maintenanceAuth())return;
  String d=server.arg("domain");if(!normalize(d)){result(false,"Dominio invalido");return;}
  int at=-1;for(int i=0;i<allowCount;i++)if(allowArr[i]==d)at=i;
  if(add&&at<0){if(allowCount>=MAX_ALLOW){result(false,"Limite de permissoes");return;}allowArr[allowCount++]=d;if(!persistPolicy(exportPolicy())){allowArr[--allowCount]="";result(false,"Falha LittleFS");return;}}
  if(!add&&at>=0){for(int i=at;i<allowCount-1;i++)allowArr[i]=allowArr[i+1];allowArr[--allowCount]="";
    if(!persistPolicy(exportPolicy())){for(int i=allowCount;i>at;i--)allowArr[i]=allowArr[i-1];allowArr[at]=d;allowCount++;result(false,"Falha LittleFS");return;}}
  clearCache();result(true,"Lista de permissoes salva");
}
static File uploadListFile;
static bool uploadListOk=false,uploadListOwn=false;
static size_t uploadListBytes=0;
static String uploadListMsg;
static void listUpload(){
  HTTPUpload &u=server.upload();
  if(u.status==UPLOAD_FILE_START){
    uploadListOk=false;uploadListOwn=false;uploadListBytes=0;uploadListMsg="Upload recusado";
    if(!uploadAuth()||!HBList::mounted||HBList::busy.exchange(true))return;
    uploadListOwn=true;uploadListFile=LittleFS.open("/blocklist.tmp","w");uploadListOk=bool(uploadListFile);
  }else if(u.status==UPLOAD_FILE_WRITE&&uploadListOwn&&uploadListOk){
    if(u.currentSize>HBList::FILE_LIMIT-uploadListBytes||uploadListFile.write(u.buf,u.currentSize)!=u.currentSize)uploadListOk=false;
    else uploadListBytes+=u.currentSize;
  }else if((u.status==UPLOAD_FILE_END||u.status==UPLOAD_FILE_ABORTED)&&uploadListOwn){
    uploadListFile.close();uploadListOk=uploadListOk&&u.status==UPLOAD_FILE_END&&uploadListBytes&&HBList::installTemp();
    if(!uploadListOk)LittleFS.remove("/blocklist.tmp");
    uploadListMsg=uploadListOk?"Lista importada":"Lista rejeitada; anterior preservada";
    HBList::state(uploadListMsg.c_str());HBList::busy=false;uploadListOwn=false;
  }
}
static bool otaRequest=false;
static void otaUpload(){
  HTTPUpload &u=server.upload();
  if(u.status==UPLOAD_FILE_START){otaRequest=false;HBOta::success=false;if(uploadAuth()&&!HBList::busy)otaRequest=HBOta::start();}
  else if(u.status==UPLOAD_FILE_WRITE&&otaRequest)HBOta::chunk(u.buf,u.currentSize);
  else if(u.status==UPLOAD_FILE_END&&otaRequest){HBOta::finish();otaRequest=false;}
  else if(u.status==UPLOAD_FILE_ABORTED&&otaRequest){HBOta::abort("Upload cancelado");otaRequest=false;}
}
static void serveFile(const char *path,const char *name,const char *contentType){
  if(!requireAuth())return;
  File f=LittleFS.open(path,"r");if(!f){server.send(404,"text/plain","Arquivo indisponivel");return;}
  server.sendHeader("Content-Disposition",String("attachment; filename=")+name);server.streamFile(f,contentType);f.close();
}
static void registerMaintenance(){
  server.on("/api/maintenance",HTTP_GET,[](){
    if(!requireAuth())return;
    String j="{\"external\":"+String(HBList::count())+",\"fs\":"+String(HBList::mounted?"true":"false")+",\"busy\":"+String(HBList::busy?"true":"false");
    j+=",\"listStatus\":"+jsonString(HBList::message())+",\"auto\":"+String(autoLists?"true":"false")+",\"dot\":"+String(useDot?"true":"false");
    j+=",\"clock\":"+String(time(nullptr)>1700000000?"true":"false")+",\"ota\":"+String(HBOta::ready()?"true":"false")+",\"otaStatus\":"+jsonString(HBOta::message);
    j+=",\"allowed\":"+allowJson()+",\"devices\":"+HBTelemetry::clients()+",\"health\":"+HBTelemetry::health()+"}";
    sendJson(j);
  });
  server.on("/api/allow/add",HTTP_POST,[](){changeAllow(true);});
  server.on("/api/allow/del",HTTP_POST,[](){changeAllow(false);});
  server.on("/api/maintenance/config",HTTP_POST,[](){
    if(!maintenanceAuth())return;
    String a=server.arg("auto"),d=server.arg("dot");if((a!="0"&&a!="1")||(d!="0"&&d!="1")){result(false,"Config invalida");return;}
    bool oldA=autoLists,oldD=useDot;autoLists=a=="1";useDot=d=="1";
    if(!persistPolicy(exportPolicy())){autoLists=oldA;useDot=oldD;result(false,"Falha LittleFS");return;}
    clearCache();HBTls::close();result(true,"Configuracao salva");
  });
  server.on("/api/list/update",HTTP_POST,[](){if(!maintenanceAuth())return;bool ok=HBList::request();result(ok,ok?"Atualizacao iniciada":"Verifique LittleFS, PSRAM, relogio e Wi-Fi");});
  server.on("/api/list/import",HTTP_POST,[](){if(!maintenanceAuth())return;result(uploadListOk,uploadListMsg);uploadListOk=false;},listUpload);
  server.on("/api/list/export",HTTP_GET,[](){if(HBList::busy){server.send(409,"text/plain","Lista ocupada");return;}serveFile("/blocklist.txt","homeblock-blocklist.txt","text/plain");});
  server.on("/api/backup",HTTP_GET,[](){if(!requireAuth())return;server.sendHeader("Content-Disposition","attachment; filename=homeblock-policy.hb");server.send(200,"text/plain",exportPolicy());});
  server.on("/api/restore",HTTP_POST,[](){
    if(!maintenanceAuth())return;
    String data=server.arg("plain");if(!data.length())data=server.arg("backup");
    HBPolicy *p=new(std::nothrow) HBPolicy;
    if(!p||!parsePolicy(data,*p)){delete p;result(false,"Backup invalido; nenhuma alteracao");return;}
    if(!persistPolicy(data)){delete p;result(false,"Falha LittleFS; nenhuma alteracao");return;}
    applyPolicy(*p);delete p;result(true,"Politica restaurada");
  });
  server.on("/api/health/export",HTTP_GET,[](){serveFile("/health.csv","homeblock-health.csv","text/csv");});
  server.on("/api/health/previous",HTTP_GET,[](){serveFile("/health.prev.csv","homeblock-health-prev.csv","text/csv");});
  server.on("/api/ota",HTTP_POST,[](){
    if(!maintenanceAuth())return;bool ok=HBOta::success;result(ok,HBOta::message);
    HBOta::success=false;if(ok){delay(500);ESP.restart();}
  },otaUpload);
}
void startSetupPortal();
static void maintenanceTick(){
  // Nonblocking serial command intake; do not expose credential or arm OTA over HTTP.
  static char cmd[100];static size_t pos=0;static bool overflow=false;
  while(Serial.available()){
    int c=Serial.read();
    if(c=='\n'){
      cmd[pos]=0;String line(cmd);line.trim();if(!overflow){
        if(line.startsWith("OTA "))Serial.println(HBOta::arm(line.substring(4))?"OTA armada por 5 minutos":"SHA256 invalido ou OTA ocupada");
        else if(line=="FS INIT"&&!HBList::mounted&&!HBList::busy){Serial.println("Inicializando LittleFS por autorizacao USB");if(LittleFS.format()){Serial.println("LittleFS formatado; reiniciando");delay(200);ESP.restart();}else Serial.println("Falha na formatacao");}
        else if(line=="WIFI SETUP"&&!HBList::busy&&!HBOta::writing)startSetupPortal();
        else if(line=="WIFI CANCEL"&&mode==MODE_SETUP){delay(100);ESP.restart();}
        else if(line=="HELP")Serial.println("OTA <sha256> | FS INIT (somente se nao montado) | WIFI SETUP | WIFI CANCEL");
      }pos=0;overflow=false;
    }else if(pos<sizeof(cmd)-1)cmd[pos++]=char(c);else overflow=true;
  }
}
