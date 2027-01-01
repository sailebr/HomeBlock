// ============================================================
//  Lista embutida de domínios de anúncios e rastreadores
// ============================================================
//  O bloqueio é por SUFIXO: a entrada "doubleclick.net" bloqueia
//  também "ad.doubleclick.net", "pubads.g.doubleclick.net", etc.
//  Pelo painel web você ainda pode adicionar domínios próprios
//  (salvos na memória do ESP32) sem tocar neste arquivo.
// ============================================================

#pragma once

const char *const BLOCKLIST[] = {
  // ---- Google / YouTube (tecnologia de anúncio — NÃO quebra os vídeos) ----
  "doubleclick.net",              // maior servidor de anúncios do Google
  "googlesyndication.com",        // AdSense / Ad Manager / pagead2
  "googleadservices.com",         // conversões e cliques em anúncios
  "ads.youtube.com",              // anúncios fora do player do YouTube
  "ads.google.com",               // console de anúncios
  "admob.com",                    // anúncios dentro de apps Android/iOS
  "adservice.google.com",
  "adservices.google.com",
  "google-analytics.com",         // rastreamento de navegação
  "googletagmanager.com",         // tags de rastreamento

  // ---- Redes de anúncio e leilão programático ----
  "33across.com",
  "adform.net",
  "adition.com",
  "adnxs.com",                    // AppNexus / Xandr
  "adroll.com",
  "adtech.de",
  "adtechus.com",
  "advertising.com",              // AOL / Verizon
  "amazon-adsystem.com",          // anúncios Amazon
  "bidswitch.net",
  "buysellads.com",
  "casalemedia.com",
  "clickadu.com",
  "creativecdn.com",              // RTB House
  "criteo.com",
  "criteo.net",
  "crwdcntrl.net",                // Lotame
  "doubleverify.com",
  "ezodn.com",                    // Ezoic
  "flashtalking.com",
  "freewheel.tv",                 // anúncios em TVs e set-top
  "fwmrm.net",                     // Freewheel (vídeo/TV)
  "gumgum.com",
  "improvedigital.com",
  "indexexchange.com",
  "krxd.net",                     // Salesforce Krux
  "liadm.com",                    // LiveIntent
  "mathtag.com",                  // MediaMath
  "media.net",
  "mediamath.com",
  "mgid.com",
  "nextroll.com",
  "ogury.com",
  "openx.com",
  "openx.net",
  "outbrain.com",                 // recomendações patrocinadas
  "permutive.com",
  "revcontent.com",
  "rubiconproject.com",
  "sharethrough.com",
  "smartadserver.com",
  "smartclip.net",
  "smaato.net",
  "spotxchange.com",              // anúncios em vídeo/CTV
  "springserve.com",              // anúncios em vídeo/CTV
  "taboola.com",                  // recomendações patrocinadas
  "teads.tv",
  "triplelift.com",
  "unrulymedia.com",
  "vidazoo.com",
  "yieldlab.net",
  "yieldmo.com",

  // ---- Anúncios pop/unders e agressivos ----
  "adcash.com",
  "exoclick.com",
  "hilltopads.net",
  "onclickads.net",
  "popads.net",
  "popcash.net",
  "propellerads.com",

  // ---- Anúncios e rastreio em redes sociais ----
  "ads.facebook.com",
  "ads.linkedin.com",
  "ads.snapchat.com",
  "ads.yahoo.com",
  "an.facebook.com",
  "analytics.facebook.com",
  "analytics.tiktok.com",
  "analytics.twitter.com",
  "atdmt.com",
  "ct.pinterest.com",
  "px.ads.linkedin.com",
  "static.ads-twitter.com",

  // ---- Anúncios em apps móveis / jogos ----
  "adcolony.com",
  "applovin.com",
  "chartboost.com",
  "fyber.com",
  "inmobi.com",
  "ironsrc.com",
  "millennialmedia.com",
  "mopub.com",
  "startapp.com",
  "unityads.unity3d.com",
  "vungle.com",

  // ---- Medição, atribuição e analytics ----
  "2o7.net",                      // Adobe/Omniture
  "amplitude.com",
  "app-measurement.com",          // Firebase Analytics
  "appsflyer.com",
  "chartbeat.com",
  "chartbeat.net",
  "clicktale.com",
  "clicktale.net",
  "comscore.com",
  "histats.com",
  "hotjar.com",
  "hotjar.io",
  "imrworldwide.com",             // Nielsen
  "kissmetrics.com",
  "luckyorange.com",
  "mc.yandex.ru",                 // Yandex Metrica
  "mixpanel.com",
  "moatads.com",
  "moatpixel.com",
  "mouseflow.com",
  "mxpnl.com",
  "omtrdc.net",                   // Adobe Analytics
  "parsely.com",
  "quantserve.com",               // Quantcast
  "scorecardresearch.com",        // Comscore beacon
  "segment.io",
  "statcounter.com",

  // ---- Smart TVs e streaming ----
  "lgadstv.com",                  // anúncios em TVs LG
  "lgsmartad.com",                // anúncios em TVs LG
  "samsungads.com",               // anúncios em TVs Samsung
  "smetrics.samsung.com",          // telemetria Samsung (Adobe Analytics)
  "smetrics.samsung.com.br",       // telemetria Samsung Brasil
  "ads.roku.com",                 // anúncios em Roku
  "imageads.roku.com",             // imagens de anúncios Roku
  "logging.roku.com",              // telemetria Roku
  "iadsdk.apple.com",             // anúncios em apps Apple

  // ---- Telemetria de sistema ----
  "browser.pipe.aria.microsoft.com",
  "settings-win.data.microsoft.com",
  "vortex.data.microsoft.com",

  // ---- Fugas de DNS (impedem o aparelho de ignorar o bloqueio) ----
  "use-application-dns.net",      // canário Firefox: NXDOMAIN quando bloqueado; não afeta DoH ativado manualmente
  "dns.google",                   // Google DoH/DoT (Chrome "DNS seguro", Android "DNS particular")
  "dns.google.com",               // Google DoH (endpoint alternativo)
  "cloudflare-dns.com",           // Cloudflare 1.1.1.1 DoH/DoT
  "dns.quad9.net",                // Quad9 DoH
  "dns.adguard.com",              // AdGuard DNS DoH
  "dns.nextdns.io",               // NextDNS DoH
  "doh.opendns.com",              // OpenDNS DoH
  "dns.sb",                       // DNS.sb DoH
  "doh.cleanbrowsing.org",        // CleanBrowsing DoH
  "mask.icloud.com",              // iCloud Private Relay (desvia tudo do DNS da casa)
  "mask-h2.icloud.com",

  // ---- Anúncios regionais (RU/Ásia) ----
  "an.yandex.ru",
  "pos.baidu.com"
};

const int BLOCKLIST_COUNT = sizeof(BLOCKLIST) / sizeof(BLOCKLIST[0]);
