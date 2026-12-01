#include <WiFi.h>
#include <esp_eap_client.h>
#include <mbedtls/x509_crt.h>

#include "app.h"
#include "chatconfig.h"
#include "web.h"

struct WiFiProfile {
  const char *ssid;
  const char *password;
  const char *identity;
  const char *ca;
  const char *domain;
};

static constexpr WiFiProfile Networks[] = {
  { CHAT_WIFI_SSID, CHAT_WIFI_PASSWORD, CHAT_WIFI_IDENTITY, CHAT_WIFI_PEAP_CA, CHAT_WIFI_PEAP_DOMAIN },
#ifdef CHAT_WIFI_FALLBACK_1_SSID
  { CHAT_WIFI_FALLBACK_1_SSID, CHAT_WIFI_FALLBACK_1_PASSWORD, CHAT_WIFI_FALLBACK_1_IDENTITY,
    CHAT_WIFI_FALLBACK_1_PEAP_CA, CHAT_WIFI_FALLBACK_1_PEAP_DOMAIN },
#endif
#ifdef CHAT_WIFI_FALLBACK_2_SSID
  { CHAT_WIFI_FALLBACK_2_SSID, CHAT_WIFI_FALLBACK_2_PASSWORD, CHAT_WIFI_FALLBACK_2_IDENTITY,
    CHAT_WIFI_FALLBACK_2_PEAP_CA, CHAT_WIFI_FALLBACK_2_PEAP_DOMAIN },
#endif
};

static size_t networkIndex = 0;
static unsigned lastAttempt = 0;
static bool wifiStarted = false;

static bool enablePeap(const WiFiProfile &profile) {
  const auto *ca = reinterpret_cast<const unsigned char *>(profile.ca);
  const size_t caSize = strlen(profile.ca) + 1;
  mbedtls_x509_crt certificate;
  mbedtls_x509_crt_init(&certificate);
  const int certificateError = mbedtls_x509_crt_parse(&certificate, ca, caSize);
  mbedtls_x509_crt_free(&certificate);
  if (certificateError) return false;

  const auto *identity = reinterpret_cast<const unsigned char *>(profile.identity);
  const auto *password = reinterpret_cast<const unsigned char *>(profile.password);
  return esp_eap_client_set_eap_methods(ESP_EAP_TYPE_PEAP) == ESP_OK && esp_eap_client_set_ca_cert(ca, caSize) == ESP_OK && (!*profile.domain || esp_eap_client_set_domain_name(profile.domain) == ESP_OK) && esp_eap_client_set_identity(identity, strlen(profile.identity)) == ESP_OK && esp_eap_client_set_username(identity, strlen(profile.identity)) == ESP_OK && esp_eap_client_set_password(password, strlen(profile.password)) == ESP_OK && esp_eap_client_set_disable_time_check(time(nullptr) < Config::EarliestValidTime) == ESP_OK && esp_wifi_sta_enterprise_enable() == ESP_OK;
}

static void connectWiFi() {
  lastAttempt = millis();
  const WiFiProfile &profile = Networks[networkIndex];
  const bool peap = *profile.identity;
  if ((peap && !enablePeap(profile)) || !WiFi.STA.connect(profile.ssid, peap ? nullptr : profile.password)) {
    Serial.printf("Could not start Wi-Fi profile %u. Check its settings.\n", static_cast<unsigned>(networkIndex + 1));
  }
}

void setup() {
  Serial.begin(115200);
  constexpr char apiKey[] = CHAT_BIGMODEL_API_KEY;
  if (sizeof(apiKey) <= 1 || strspn(apiKey, "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789._-") != sizeof(apiKey) - 1) {
    Serial.println("Set a valid BigModel API key in ChatGLM/secrets.h.");
    return;
  }
  for (const WiFiProfile &network : Networks) {
    if (!*network.ssid || strlen(network.ssid) > 32 || (*network.identity && (!*network.ca || !*network.password))) {
      Serial.println("Check the Wi-Fi SSIDs and the PEAP credentials and CA certificates.");
      return;
    }
  }
  WiFi.persistent(false);
  if (!WiFi.mode(WIFI_STA) || !beginApp() || !beginWeb()) return;
  WiFi.setAutoReconnect(false);
  wifiStarted = true;
  Serial.println("Connecting to Wi-Fi...");
  connectWiFi();
}

void loop() {
  static IPAddress announcedIp;
  if (wifiStarted) {
    if (WiFi.status() == WL_CONNECTED) {
      const IPAddress ip = WiFi.localIP();
      if (ip != announcedIp) {
        announcedIp = ip;
        configTime(0, 0, Config::TimeServer, "time.cloudflare.com");
        Serial.printf("Chat interface: http://%s:%u/\n", ip.toString().c_str(), Config::WebPort);
      }
    } else if (announcedIp != IPAddress()) {
      announcedIp = IPAddress();
      lastAttempt = millis();
      const bool peap = *Networks[networkIndex].identity;
      if ((peap && esp_eap_client_set_disable_time_check(time(nullptr) < Config::EarliestValidTime) != ESP_OK) || !WiFi.reconnect()) Serial.println("Could not reconnect to the current Wi-Fi profile.");
    } else if (millis() - lastAttempt >= 20000) {
      WiFi.disconnect();
      if (!*Networks[networkIndex].identity || esp_wifi_sta_enterprise_disable() == ESP_OK) {
        networkIndex = (networkIndex + 1) % (sizeof(Networks) / sizeof(Networks[0]));
        connectWiFi();
      } else {
        lastAttempt = millis();
        Serial.println("Could not deactivate the previous PEAP profile.");
      }
    }
    handleButtons();
  }
  delay(20);
}
