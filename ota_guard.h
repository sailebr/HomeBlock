#pragma once
#include <Update.h>
#include <mbedtls/sha256.h>
#include "policy_core.h"
namespace HBOta {
static uint8_t expected[32];
static uint32_t armedAt=0;
static bool armed=false,writing=false,success=false;
static mbedtls_sha256_context sha;
static String message="OTA desarmada";
static bool arm(const String &digest){
  uint8_t value[32];if(writing||!HB3::hexDigest(digest.c_str(),value))return false;
  memcpy(expected,value,32);armedAt=millis();armed=true;success=false;message="OTA armada por USB por 5 minutos";return true;
}
static bool ready(){return armed&&millis()-armedAt<300000UL;}
static void abort(const char *why){if(writing){Update.abort();mbedtls_sha256_free(&sha);}writing=false;armed=false;success=false;message=why;}
static bool start(){
  success=false;if(!ready()){message="Arme por USB antes de enviar";return false;}
  armed=false;if(!Update.begin(UPDATE_SIZE_UNKNOWN,U_FLASH)){message="Particao OTA indisponivel";return false;}
  mbedtls_sha256_init(&sha);if(mbedtls_sha256_starts_ret(&sha,0)){Update.abort();mbedtls_sha256_free(&sha);message="Falha SHA256";return false;}writing=true;return true;
}
static void chunk(const uint8_t *data,size_t size){
  if(!writing)return;
  if(mbedtls_sha256_update_ret(&sha,data,size)||Update.write(const_cast<uint8_t*>(data),size)!=size)abort("Falha escrita OTA");
}
static void finish(){
  if(!writing)return;
  uint8_t got[32];int rc=mbedtls_sha256_finish_ret(&sha,got);
  if(rc||memcmp(got,expected,32)){abort("SHA256 divergente; firmware rejeitado");return;}
  mbedtls_sha256_free(&sha);writing=false;
  success=Update.end(true);if(!success)Update.abort();message=success?"Firmware validado; reiniciando":"Imagem OTA recusada";
}
}
