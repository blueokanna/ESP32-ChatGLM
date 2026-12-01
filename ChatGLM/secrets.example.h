#pragma once

#define CHAT_WIFI_SSID ""
#define CHAT_WIFI_PASSWORD ""
#define CHAT_WIFI_IDENTITY ""  // Empty for personal Wi-Fi. Otherwise, use PEAP identity.
#define CHAT_WIFI_PEAP_CA ""   // PEM CA certificate provided by the network administrator.
#define CHAT_WIFI_PEAP_DOMAIN ""  // Expected RADIUS certificate name, when available.
#define CHAT_BIGMODEL_API_KEY ""
#define CHAT_WEB_PASSWORD ""   // 12–64 visible ASCII characters, without spaces. User name: chat.

// Optional fallback profiles. Uncomment a complete block to enable its network.
// #define CHAT_WIFI_FALLBACK_1_SSID ""
// #define CHAT_WIFI_FALLBACK_1_PASSWORD ""
// #define CHAT_WIFI_FALLBACK_1_IDENTITY ""
// #define CHAT_WIFI_FALLBACK_1_PEAP_CA ""
// #define CHAT_WIFI_FALLBACK_1_PEAP_DOMAIN ""
// #define CHAT_WIFI_FALLBACK_2_SSID ""
// #define CHAT_WIFI_FALLBACK_2_PASSWORD ""
// #define CHAT_WIFI_FALLBACK_2_IDENTITY ""
// #define CHAT_WIFI_FALLBACK_2_PEAP_CA ""
// #define CHAT_WIFI_FALLBACK_2_PEAP_DOMAIN ""
