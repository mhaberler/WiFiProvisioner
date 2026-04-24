/**
 * AP+STA Provisioning Example
 *
 * Demonstrates the optional AP+STA provisioning mode where the setup access
 * point stays active while the device attempts to connect to the selected
 * Wi-Fi network as a station. The user can see connection progress, receive
 * clear failure messages, and retry without rebooting. The setup AP shuts
 * down only after a successful connection has been confirmed.
 *
 * Memory note: AP+STA mode requires a small amount of additional RAM during
 * provisioning for state tracking. The overhead is negligible and is freed
 * once provisioning completes.
 *
 * Hardware: any ESP32 or ESP32-S3 board.
 */

#include <Preferences.h>
#include <WiFi.h>
#include <WiFiProvisioner.h>

const int buttonPin = 9; // GPIO pin for the built-in BOOT button

WiFiProvisioner provisioner;
Preferences preferences;

// Connect to WiFi using stored credentials
bool connectToWiFi() {
  preferences.begin("wifi-creds", true);
  String savedSSID = preferences.getString("ssid", "");
  String savedPassword = preferences.getString("password", "");
  preferences.end();

  if (savedSSID.isEmpty()) {
    Serial.println("No saved Wi-Fi credentials found.");
    return false;
  }

  Serial.printf("Connecting to saved Wi-Fi: %s\n", savedSSID.c_str());
  if (savedPassword.isEmpty()) {
    WiFi.begin(savedSSID.c_str());
  } else {
    WiFi.begin(savedSSID.c_str(), savedPassword.c_str());
  }

  unsigned long startTime = millis();
  while (WiFi.status() != WL_CONNECTED) {
    if (millis() - startTime > 10000) {
      Serial.println("Failed to connect to saved Wi-Fi.");
      return false;
    }
    delay(500);
  }

  Serial.printf("Connected! IP: %s\n", WiFi.localIP().toString().c_str());
  return true;
}

void setup() {
  Serial.begin(115200);

  pinMode(buttonPin, INPUT_PULLUP);

  // Enable AP+STA provisioning mode.
  // The setup AP stays active while connection attempts run in the background.
  // The frontend polls /status for progress and shows failure details so
  // the user can retry without rebooting.
  provisioner
      .enableApStaProvisioningMode(true)
      .setKeepApDuringConnect(true)          // keep AP active after success
      .setApShutdownDelayAfterSuccess(15000) // 15 s to view success page
      .setConnectionAttemptTimeout(20000)    // 20 s per attempt
      .setDetailedConnectionStatus(true)     // include messages in /status
      .setScanNetworksOnPortalStart(true);   // auto-scan on page load

  // onSuccess is only called after the device has connected AND obtained an
  // IP address, so credentials saved here are always valid.
  provisioner.onSuccess([](const char *ssid, const char *password,
                           const char *input) {
    Serial.printf("Provisioning successful! SSID: %s\n", ssid);
    preferences.begin("wifi-creds", false);
    preferences.putString("ssid", String(ssid));
    if (password) {
      preferences.putString("password", String(password));
    } else {
      preferences.remove("password");
    }
    preferences.end();
    Serial.println("Credentials saved.");
  });

  provisioner.onFactoryReset([]() {
    Serial.println("Factory reset triggered! Clearing saved credentials...");
    preferences.begin("wifi-creds", false);
    preferences.clear();
    preferences.end();
  });

  if (!connectToWiFi()) {
    Serial.println("Starting provisioning portal...");
    provisioner.startProvisioning();
  }
}

void loop() {
  // Hold the BOOT button to re-enter provisioning at any time.
  if (digitalRead(buttonPin) == LOW) {
    Serial.println("Button pressed. Starting provisioning...");
    provisioner.startProvisioning();
  }
}
