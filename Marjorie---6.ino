
#define ENABLE_USER_AUTH
#define ENABLE_DATABASE

#include <Arduino.h>
#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <FirebaseClient.h>
#include <DHT.h>
#include <LittleFS.h>
#include <WebServer.h>
#include <Preferences.h>
#include <time.h>

#define API_KEY          "AIzaSyCN5MFTQ5fsVjnLY79kNe3YkDRPrbIoH5Y"
#define USER_EMAIL       "marjorienabat7@gmail.com"
#define USER_PASSWORD    "Marjorienabat123***"
#define DATABASE_URL     "https://marjoriee-f48ef-default-rtdb.firebaseio.com"

// ================= HARDWARE PINS ===========================

#define DHT_PIN          4
#define DHT_TYPE         DHT11

#define RELAY1_PIN       26
#define RELAY2_PIN       27

// Most relay modules are ACTIVE LOW.
// If your relay operates in reverse, change true to false.
#define RELAY_ACTIVE_LOW true

// ================= WIFI MANAGER ============================

#define AP_SSID          "Marjorie_Setup"

IPAddress AP_IP(192, 168, 4, 1);
IPAddress AP_GATEWAY(192, 168, 4, 1);
IPAddress AP_SUBNET(255, 255, 255, 0);

// ================= TIME SETTINGS ===========================

const long GMT_OFFSET_SEC = 8L * 60L * 60L;
const int DAYLIGHT_OFFSET_SEC = 0;

// ================= INTERVALS ===============================

const unsigned long SENSOR_INTERVAL = 10000;

// ================= OBJECTS ==================================

WebServer server(80);
Preferences preferences;
DHT dht(DHT_PIN, DHT_TYPE);

WiFiClientSecure sslClient;
WiFiClientSecure relay1SslClient;
WiFiClientSecure relay2SslClient;

using AsyncClient = AsyncClientClass;

AsyncClient firebaseClient(sslClient);
AsyncClient relay1Client(relay1SslClient);
AsyncClient relay2Client(relay2SslClient);

UserAuth user_auth(API_KEY, USER_EMAIL, USER_PASSWORD);

FirebaseApp app;
RealtimeDatabase Database;

// ================= GLOBAL VARIABLES ========================

String savedSSID = "";
String savedPassword = "";

bool wifiCredentialsSaved = false;
bool firebaseStarted = false;
bool relayStreamsStarted = false;

bool relay1State = false;
bool relay2State = false;

unsigned long lastSensorRead = 0;
unsigned long lastWiFiReport = 0;

// ============================================================
// WIFI MANAGER HTML
// ============================================================

const char WIFI_PAGE[] PROGMEM = R"HTML(
<!DOCTYPE html>
<html lang="en">

<head>
<meta charset="UTF-8">
<meta name="viewport" content="width=device-width, initial-scale=1.0">

<title>Marjorie WiFi Manager</title>

<style>

* {
  box-sizing: border-box;
  font-family: Arial, sans-serif;
}

body {
  margin: 0;
  padding: 20px;
  min-height: 100vh;
  background: linear-gradient(135deg,#e9d5ff,#ffffff,#fbcfe8);
  color: #581c87;
}

.container {
  max-width: 450px;
  margin: 35px auto;
  background: white;
  padding: 28px;
  border-radius: 20px;
  border: 1px solid #e9d5ff;
  box-shadow: 0 10px 25px rgba(126,34,206,.15);
}

h1 {
  text-align: center;
  color: #7e22ce;
  font-size: 25px;
}

.description {
  text-align: center;
  color: #a21caf;
  line-height: 1.5;
}

label {
  display: block;
  margin-top: 20px;
  margin-bottom: 8px;
  font-weight: bold;
}

input {
  width: 100%;
  padding: 13px;
  border: 2px solid #c084fc;
  border-radius: 10px;
  font-size: 16px;
  outline: none;
}

input:focus {
  border-color: #9333ea;
}

button {
  width: 100%;
  margin-top: 24px;
  padding: 14px;
  border: none;
  border-radius: 10px;
  background: linear-gradient(135deg,#c084fc,#9333ea);
  color: white;
  font-weight: bold;
  font-size: 16px;
  cursor: pointer;
}

.note {
  margin-top: 20px;
  font-size: 13px;
  text-align: center;
  line-height: 1.5;
  color: #a21caf;
}

</style>
</head>

<body>

<div class="container">

<h1>🌷 Marjorie WiFi Manager</h1>

<p class="description">
Connect your ESP32 to your home WiFi network.
</p>

<form action="/save-wifi" method="POST">

<label>WiFi Name (SSID)</label>

<input
  type="text"
  name="ssid"
  maxlength="32"
  required
  autocomplete="off"
>

<label>WiFi Password</label>

<input
  type="password"
  name="password"
  maxlength="64"
  autocomplete="new-password"
>

<button type="submit">
SAVE WIFI
</button>

</form>

<p class="note">
After saving, the ESP32 will restart and connect to your home WiFi.
Check the Serial Monitor for the new dashboard IP address.
</p>

</div>

</body>
</html>
)HTML";

// ============================================================
// WIFI SAVED PAGE
// ============================================================

const char SAVED_PAGE[] PROGMEM = R"HTML(
<!DOCTYPE html>
<html>

<head>
<meta charset="UTF-8">
<meta name="viewport" content="width=device-width, initial-scale=1.0">
<title>WiFi Saved</title>
</head>

<body style="
font-family:Arial;
background:#f3e8ff;
color:#581c87;
text-align:center;
padding:30px;
">

<h2>🌷 WiFi Details Saved!</h2>

<p>
The ESP32 will restart and connect to your home WiFi.
</p>

<p>
Reconnect your cellphone or computer to your home WiFi.
</p>

<p>
Check the ESP32 Serial Monitor for the new dashboard IP address.
</p>

</body>
</html>
)HTML";

// ============================================================
// LOAD WIFI CREDENTIALS
// ============================================================

void loadWiFiCredentials() {

  preferences.begin("marjorie-wifi", true);

  savedSSID = preferences.getString("ssid", "");
  savedPassword = preferences.getString("password", "");

  preferences.end();

  wifiCredentialsSaved = savedSSID.length() > 0;

  Serial.println("[MARJORIE WIFI] Credentials loaded.");
}

// ============================================================
// SAVE WIFI CREDENTIALS
// ============================================================

void saveWiFiCredentials(
  const String &ssid,
  const String &password
) {

  preferences.begin("marjorie-wifi", false);

  preferences.putString("ssid", ssid);
  preferences.putString("password", password);

  preferences.end();

  Serial.println("[MARJORIE WIFI] Credentials saved.");
}

// ============================================================
// START OPEN WIFI ACCESS POINT
// ============================================================

void startSetupAccessPoint() {

  WiFi.mode(WIFI_AP_STA);

  WiFi.softAPConfig(
    AP_IP,
    AP_GATEWAY,
    AP_SUBNET
  );

  bool result = WiFi.softAP(AP_SSID);

  Serial.println();
  Serial.println("========================================");
  Serial.println("[MARJORIE WIFI MANAGER]");
  Serial.println("========================================");

  if (result) {

    Serial.println("[WiFi Manager] OPEN SETUP NETWORK");

    Serial.print("[WiFi Manager] SSID: ");
    Serial.println(AP_SSID);

    Serial.println("[WiFi Manager] Password: NONE");

    Serial.print("[WiFi Manager] Setup IP: http://");
    Serial.println(WiFi.softAPIP());

  } else {

    Serial.println("[WiFi Manager] ERROR: AP failed to start.");
  }
}

// ============================================================
// CONNECT TO SAVED HOME WIFI
// ============================================================

void connectToSavedWiFi() {

  if (!wifiCredentialsSaved) {

    Serial.println("[MARJORIE WIFI] No saved home WiFi.");

    Serial.println(
      "[MARJORIE WIFI] Connect to Marjorie_Setup."
    );

    Serial.println(
      "[MARJORIE WIFI] Open http://192.168.4.1"
    );

    return;
  }

  Serial.println();
  Serial.println("[MARJORIE WIFI] Connecting to home WiFi...");

  Serial.print("[MARJORIE WIFI] SSID: ");
  Serial.println(savedSSID);

  WiFi.begin(
    savedSSID.c_str(),
    savedPassword.c_str()
  );
}

// ============================================================
// WEB SERVER ROUTES
// ============================================================

void setupWebRoutes() {

  // ROOT PAGE
  // If opened through ESP32 AP IP:
  // SHOW WIFI MANAGER
  //
  // If opened through router/home WiFi IP:
  // SHOW DASHBOARD

  server.on("/", HTTP_GET, []() {

    IPAddress localAddress = server.client().localIP();

    Serial.print("[MARJORIE WEB] Request received through: ");
    Serial.println(localAddress);

    if (localAddress == WiFi.softAPIP()) {

      Serial.println(
        "[MARJORIE WIFI MANAGER] Setup page opened."
      );

      server.send_P(
        200,
        "text/html",
        WIFI_PAGE
      );

      return;
    }

    Serial.println(
      "[MARJORIE DASHBOARD] Dashboard page requested."
    );

    if (LittleFS.exists("/index.html")) {

      File file = LittleFS.open("/index.html", "r");

      server.streamFile(
        file,
        "text/html"
      );

      file.close();

    } else {

      server.send(
        500,
        "text/plain",
        "index.html not found. Upload the LittleFS data folder."
      );
    }
  });

  // WIFI MANAGER PAGE

  server.on("/wifi", HTTP_GET, []() {

    server.send_P(
      200,
      "text/html",
      WIFI_PAGE
    );
  });

  server.on("/change-wifi", HTTP_GET, []() {

    server.send_P(
      200,
      "text/html",
      WIFI_PAGE
    );
  });

  // SAVE WIFI DETAILS

  server.on("/save-wifi", HTTP_POST, []() {

    String ssid = server.arg("ssid");
    String password = server.arg("password");

    ssid.trim();

    if (ssid.length() == 0) {

      server.send(
        400,
        "text/plain",
        "WiFi name is required."
      );

      return;
    }

    saveWiFiCredentials(
      ssid,
      password
    );

    server.send_P(
      200,
      "text/html",
      SAVED_PAGE
    );

    Serial.println(
      "[MARJORIE WIFI MANAGER] Restarting ESP32..."
    );

    delay(1500);

    ESP.restart();
  });

  // CSS AND JAVASCRIPT FILES

  server.onNotFound([]() {

    String path = server.uri();

    if (
      path.endsWith(".css") &&
      LittleFS.exists(path)
    ) {

      File file = LittleFS.open(path, "r");

      server.streamFile(
        file,
        "text/css"
      );

      file.close();

      return;
    }

    if (
      path.endsWith(".js") &&
      LittleFS.exists(path)
    ) {

      File file = LittleFS.open(path, "r");

      server.streamFile(
        file,
        "application/javascript"
      );

      file.close();

      return;
    }

    if (path == "/favicon.ico") {

      server.send(204);

      return;
    }

    server.send(
      404,
      "text/plain",
      "File not found: " + path
    );
  });
}

// ============================================================
// FIREBASE CALLBACK
// ============================================================

void processFirebaseResult(AsyncResult &result) {

  if (!result.isResult()) {
    return;
  }

  if (result.isEvent()) {

    Firebase.printf(
      "[MARJORIE FIREBASE EVENT] %s | %s | Code: %d\n",
      result.uid().c_str(),
      result.eventLog().message().c_str(),
      result.eventLog().code()
    );
  }

  if (result.isError()) {

    Firebase.printf(
      "[MARJORIE FIREBASE ERROR] %s | Code: %d\n",
      result.error().message().c_str(),
      result.error().code()
    );
  }

  if (result.available()) {

    Firebase.printf(
      "[MARJORIE FIREBASE RESULT] %s | %s\n",
      result.uid().c_str(),
      result.c_str()
    );
  }
}

// ============================================================
// RELAY OUTPUT
// ============================================================

void applyRelay(
  uint8_t pin,
  bool state
) {

  if (RELAY_ACTIVE_LOW) {

    digitalWrite(
      pin,
      state ? LOW : HIGH
    );

  } else {

    digitalWrite(
      pin,
      state ? HIGH : LOW
    );
  }
}

// ============================================================
// UPLOAD RELAY STATUS TO FIREBASE
// ============================================================

void writeRelayStatus(
  const char *node,
  bool state
) {

  if (!app.ready()) {
    return;
  }

  String path = String("/Relay_Status/") + node;

  Database.set<bool>(
    firebaseClient,
    path,
    state,
    processFirebaseResult,
    "relayStatus"
  );
}

// ============================================================
// RELAY 1 FIREBASE STREAM
// ============================================================

void processRelay1(AsyncResult &result) {

  if (!result.isResult()) {
    return;
  }

  if (!result.available()) {
    return;
  }

  RealtimeDatabaseResult &stream =
    result.to<RealtimeDatabaseResult>();

  if (!stream.isStream()) {
    return;
  }

  String event = stream.event();

  if (event != "put" && event != "patch") {
    return;
  }

  String dataPath = stream.dataPath();

  // Ignore non-boolean or unrelated stream events.
  if (dataPath != "/" && dataPath != "") {
    return;
  }

  relay1State = stream.to<bool>();

  applyRelay(
    RELAY1_PIN,
    relay1State
  );

  Serial.print("[MARJORIE RELAY 1] Status: ");

  Serial.println(
    relay1State ? "ON" : "OFF"
  );

  writeRelayStatus(
    "LED1",
    relay1State
  );
}

// ============================================================
// RELAY 2 FIREBASE STREAM
// ============================================================

void processRelay2(AsyncResult &result) {

  if (!result.isResult()) {
    return;
  }

  if (!result.available()) {
    return;
  }

  RealtimeDatabaseResult &stream =
    result.to<RealtimeDatabaseResult>();

  if (!stream.isStream()) {
    return;
  }

  String event = stream.event();

  if (event != "put" && event != "patch") {
    return;
  }

  String dataPath = stream.dataPath();

  if (dataPath != "/" && dataPath != "") {
    return;
  }

  relay2State = stream.to<bool>();

  applyRelay(
    RELAY2_PIN,
    relay2State
  );

  Serial.print("[MARJORIE RELAY 2] Status: ");

  Serial.println(
    relay2State ? "ON" : "OFF"
  );

  writeRelayStatus(
    "LED2",
    relay2State
  );
}

// ============================================================
// INITIALIZE FIREBASE
// ============================================================

void startFirebase() {

  if (firebaseStarted) {
    return;
  }

  if (WiFi.status() != WL_CONNECTED) {
    return;
  }

  sslClient.setInsecure();
  relay1SslClient.setInsecure();
  relay2SslClient.setInsecure();

  Serial.println(
    "[MARJORIE FIREBASE] Initializing Firebase..."
  );

  initializeApp(
    firebaseClient,
    app,
    getAuth(user_auth),
    processFirebaseResult,
    "marjorieAuth"
  );

  app.getApp<RealtimeDatabase>(Database);

  Database.url(DATABASE_URL);

  firebaseStarted = true;
}

// ============================================================
// START RELAY STREAMS
// ============================================================

void startRelayStreams() {

  if (relayStreamsStarted) {
    return;
  }

  if (!app.ready()) {
    return;
  }

  Serial.println(
    "[MARJORIE FIREBASE] Starting relay streams..."
  );

  Database.get(
    relay1Client,
    "/Relay_Control/LED1",
    processRelay1,
    true,
    "relay1Stream"
  );

  Database.get(
    relay2Client,
    "/Relay_Control/LED2",
    processRelay2,
    true,
    "relay2Stream"
  );

  relayStreamsStarted = true;
}

// ============================================================
// GET PHILIPPINE DATE AND TIME
// ============================================================

bool getLocalTimestamp(
  String &date,
  String &clock
) {

  struct tm timeinfo;

  if (!getLocalTime(&timeinfo, 1000)) {
    return false;
  }

  char dateBuffer[16];
  char timeBuffer[16];

  strftime(
    dateBuffer,
    sizeof(dateBuffer),
    "%Y-%m-%d",
    &timeinfo
  );

  strftime(
    timeBuffer,
    sizeof(timeBuffer),
    "%H:%M:%S",
    &timeinfo
  );

  date = String(dateBuffer);
  clock = String(timeBuffer);

  return true;
}

// ============================================================
// READ DHT11 AND UPLOAD TO FIREBASE
// ============================================================

void sampleSensor() {

  float temperature = dht.readTemperature();
  float humidity = dht.readHumidity();

  if (
    isnan(temperature) ||
    isnan(humidity)
  ) {

    Serial.println(
      "[MARJORIE DHT11 ERROR] Failed to read sensor."
    );

    return;
  }

  String date;
  String clock;

  if (!getLocalTimestamp(date, clock)) {

    Serial.printf(
      "[MARJORIE SENSOR] Temperature: %.1f C | Humidity: %.1f %%\n",
      temperature,
      humidity
    );

    Serial.println(
      "[MARJORIE TIME] Waiting for time synchronization."
    );

    return;
  }

  Serial.println();
  Serial.println("----------------------------------------");

  Serial.printf(
    "[MARJORIE SENSOR] Date: %s\n",
    date.c_str()
  );

  Serial.printf(
    "[MARJORIE SENSOR] Time: %s\n",
    clock.c_str()
  );

  Serial.printf(
    "[MARJORIE SENSOR] Temperature: %.1f C\n",
    temperature
  );

  Serial.printf(
    "[MARJORIE SENSOR] Humidity: %.1f %%\n",
    humidity
  );

  if (app.ready()) {

    String path =
      "/ESP32_Data/" + date + "/" + clock;

    String json =
      "{\"temperature\":" +
      String(temperature, 1) +
      ",\"humidity\":" +
      String(humidity, 1) +
      "}";

    Database.set<object_t>(
      firebaseClient,
      path,
      object_t(json),
      processFirebaseResult,
      "sensorUpload"
    );

    Serial.println(
      "[MARJORIE FIREBASE] Sensor upload submitted."
    );

  } else {

    Serial.println(
      "[MARJORIE FIREBASE] Firebase is not ready."
    );
  }

  Serial.println("----------------------------------------");
}

// ============================================================
// REPORT HOME WIFI IP
// ============================================================

void reportWiFiStatus() {

  if (WiFi.status() != WL_CONNECTED) {
    return;
  }

  if (millis() - lastWiFiReport < 15000) {
    return;
  }

  lastWiFiReport = millis();

  Serial.println();
  Serial.println("========================================");

  Serial.println("[MARJORIE WIFI] HOME WIFI CONNECTED");

  Serial.print("[MARJORIE WIFI] Router SSID: ");
  Serial.println(WiFi.SSID());

  Serial.print("[MARJORIE WIFI] Dashboard IP: http://");
  Serial.println(WiFi.localIP());

  Serial.println(
    "[MARJORIE WIFI] Open this IP in Chrome."
  );

  Serial.println("========================================");
}

// ============================================================
// SETUP
// ============================================================

void setup() {

  Serial.begin(115200);

  delay(1000);

  Serial.println();
  Serial.println("========================================");
  Serial.println("       MARJORIE NABAT PROJECT");
  Serial.println(" ESP32 + DHT11 + FIREBASE + 2 RELAYS");
  Serial.println("========================================");

  // RELAY SETUP

  pinMode(RELAY1_PIN, OUTPUT);
  pinMode(RELAY2_PIN, OUTPUT);

  relay1State = false;
  relay2State = false;

  applyRelay(RELAY1_PIN, false);
  applyRelay(RELAY2_PIN, false);

  Serial.println(
    "[MARJORIE RELAY] Both relays initialized OFF."
  );

  // DHT11 SETUP

  dht.begin();

  Serial.println(
    "[MARJORIE DHT11] Sensor initialized."
  );

  // LITTLEFS SETUP

  if (!LittleFS.begin(true)) {

    Serial.println(
      "[MARJORIE LITTLEFS ERROR] Filesystem mount failed."
    );

  } else {

    Serial.println(
      "[MARJORIE LITTLEFS] Filesystem mounted."
    );
  }

  // LOAD SAVED WIFI

  loadWiFiCredentials();

  // START ESP32 OPEN ACCESS POINT

  startSetupAccessPoint();

  // CONNECT TO HOME WIFI IF SAVED

  connectToSavedWiFi();

  // START WEB SERVER

  setupWebRoutes();

  server.begin();

  Serial.println(
    "[MARJORIE WEB SERVER] Started on port 80."
  );

  Serial.println();
  Serial.println("[MARJORIE SETUP INSTRUCTIONS]");

  Serial.println(
    "1. Connect to WiFi: Marjorie_Setup"
  );

  Serial.println(
    "2. Open: http://192.168.4.1"
  );

  Serial.println(
    "3. Enter your home WiFi details."
  );

  Serial.println(
    "4. Check Serial Monitor for dashboard IP."
  );

  // PHILIPPINE TIME

  configTime(
    GMT_OFFSET_SEC,
    DAYLIGHT_OFFSET_SEC,
    "pool.ntp.org",
    "time.google.com"
  );

  Serial.println(
    "[MARJORIE SYSTEM] Setup complete."
  );
}

// ============================================================
// MAIN LOOP
// ============================================================

void loop() {

  // HANDLE WEB REQUESTS

  server.handleClient();

  // FIREBASE LOOP

  app.loop();

  // CHECK HOME WIFI

  if (WiFi.status() == WL_CONNECTED) {

    startFirebase();

    startRelayStreams();
  }

  // PRINT HOME WIFI IP

  reportWiFiStatus();

  // SENSOR READING INTERVAL

  if (millis() - lastSensorRead >= SENSOR_INTERVAL) {

    lastSensorRead = millis();

    sampleSensor();
  }

  delay(2);
}
