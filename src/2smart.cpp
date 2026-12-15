#include "2smart.h"

// ----------------------------------------------------------HTTP-----------
String ssid_name = "Wifi_Name";  // WiFi name
String ssid_password = "";       // WiFi password
String ap_password = "";         // initial access point password, 8-63 symbols
                                 // |NOTE| if left empty, AP will start open, with no auth
String person_mail = "";
String person_id = "";
String token = "";
String host = "cloud.2smart.com";
String broker_port = "1883";
String web_auth_password = "";
const char *http_username = "admin";
// -------------------------------------------------------Production settings
String device_id = "";  // DeviceID/ MAC:adress
const char *firmware_name = product_id.c_str();
// -------------------------------------------------------MQTT variables

// MqttClient *mqtt_client = new MqttClient();
// Homie homie(mqtt_client);
// Notifier notifier(mqtt_client);
// Device device(&homie);
// WebServerBase web_server(&device);
// NtpTimeClient *time_client = new NtpTimeClient();
// Setup Pointers and allocate in setup() to avoid memory leak on ESP32
MqttClient *mqtt_client;
Homie *homie;
Notifier *notifier;
Device *device;
WebServerBase *web_server;
NtpTimeClient *time_client;

WifiClient wifi_client;

Cloud2Smart::Cloud2Smart() {}

void Cloud2Smart::setup() {
    // Serial.begin(115200);
    // while (!Serial) {
    //     delay(10);
    // }
    Serial.println("2Smart starting...");

    // Initialize pointers and allocate memory
    mqtt_client = new MqttClient();
    homie = new Homie(mqtt_client);
    notifier = new Notifier(mqtt_client);
    device = new Device(homie);
    web_server = new WebServerBase(device);
    time_client = new NtpTimeClient();

    if (!InitFiles() || !LoadConfig()) {
        Serial.println("Failed to load config, restarting...");
        delay(5000);
        ESP.restart();
    }
    String mac = WiFi.macAddress().c_str();
    if (device_id.length() <= 1) {
        Serial.printf("Device ID not set, using MAC address as device ID: %s\n", mac.c_str());
        String bufferMacAddr = WiFi.macAddress();
        bufferMacAddr.toLowerCase();
        bufferMacAddr.replace(":", "-");
        device_id = bufferMacAddr;
    }
    String ip_addr = WiFi.localIP().toString();

    // ---------------------------------------------- Homie convention init
    AutoUpdateFw *firmware = new AutoUpdateFw("Firmware", "firmware", device);                   // (name, id,device)
    Notifications *notifications = new Notifications("Notifications", "notifications", device);  // (name,id, device)
    RstButton *rstbutton = new RstButton("ResetButton", "rstbutton", device);                   // (name, id,device)

    Property *update_status = new Property("update status", "updatestate", firmware, SENSOR, false, false, "string");
    Property *update_button = new Property("update button", "update", firmware, SENSOR, true, false, "boolean");

    UpdateTime *update_time = new UpdateTime("update time", "updatetime", firmware, SENSOR, true, true, "string");

    Property *auto_update = new Property("autoUpdate", "autoupdate", firmware, SENSOR, true, true, "boolean");
    Property *fw_version = new Property("version", "version", firmware, SENSOR, false, true, "integer");
    Property *staging_option = new Property("Staging", "staging", firmware, SENSOR, true, true, "boolean");
    Property *reset_button = new Property("Reset button", "resetbutton", rstbutton, SENSOR, true, false, "boolean");
    Property *reset_state = new Property("Reset state", "resetstate", rstbutton, SENSOR, false, true, "integer", "", "%");
    // ------------- notification`s properties
    Property *system_notification = new Property("System Notifications", "system", notifications, SENSOR, true, true, "boolean");
    Property *update_notification = new Property("Update Notifications", "update", notifications, SENSOR, true, true, "boolean");

    WifiSignal *wifisignal = new WifiSignal("WiFi Signal", WIFI_SIGNAL, device,TELEMETRY, false, true, "integer");

    DeviceData device_data{device_name, device_version, product_id.c_str(), ip_addr.c_str(), "esp32", mac.c_str(), "ready",        device_id.c_str()};
    notifier->SetUserHash(person_id);

    device->SetCredentials(device_data);
    device->SetNotifier(notifier);

    Property *dev_ip = new Property("ipw", "ipw", device, TELEMETRY, false, true, "string");

    firmware->SetTimeClient(time_client);

    homie->SetDevice(device);

    WifiAp wifiAP;
    if (ssid_name == "Wifi_Name" || ssid_name == "") {
        if (ap_password.length() < 8) ap_password = "";
        wifiAP.Start(device_name, ap_password);
        web_server->Init();
    }

    while (ssid_name == "Wifi_Name" || ssid_name == "") {
        // Handling buttons and offline logic
        device->HandleCurrentState();
        wifiAP.Blink();
    }
    wifi_client.SetCredentials(ssid_name, ssid_password);
    while (!wifi_client.Connect()) {
        // Handling buttons and offline logic
        device->HandleCurrentState();
        if (erase_flag) {
            Serial.println("Setup: Erase flag detected, erasing flash...");
            EraseFlash();
        }
    }
    time_client->Init();
    web_server->Init();

    ip_addr = WiFi.localIP().toString();
    Serial.printf("IP: %s\n", ip_addr.c_str());

    while (!homie->Init(person_id, host, broker_port, token, HandleMessage)) {
        device->HandleCurrentState();
    }
    dev_ip->SetValue(ip_addr);

    // ---------------------------------------------- Homie convention end
}

void Cloud2Smart::loop() {
    wifi_client.Connect();

    // homie requires connected wifi client
    if (wifi_client.isConnected()) {
        homie->HandleCurrentState();
    } else {  // standalone mode
        device->HandleCurrentState();
    }

    if (erase_flag) {
        Serial.println("Loop: Erase flag detected, erasing flash...");
        EraseFlash();
    }
}

Device *Cloud2Smart::GetDevice() { return device; }

void HandleMessage(char *topic, byte *payload, unsigned int length) {
    homie->HandleMessage(String(topic), payload, length);
}
