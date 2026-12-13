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

// =====================================================
// VENUS FIREBASE CONFIGURATION
// =====================================================

#define API_KEY "AIzaSyD69UthfpO3blXr-bkYJ4f-vK9CiZDSsR8"

#define DATABASE_URL "https://venusjean-253b5-default-rtdb.europe-west1.firebasedatabase.app/"

// IMPORTANT:
// Palitan ang dalawang value sa ibaba ng Firebase
// Email at Password na ginawa para sa ESP32.
#define USER_EMAIL "venusjeanpamplona@gmail.com"
#define USER_PASSWORD "Benus0987"

// =====================================================
// PIN CONFIGURATION
// =====================================================

#define DHT_PIN 4
#define DHT_TYPE DHT11

#define PIR_PIN 27
#define LED1_PIN 25
#define LED2_PIN 26

DHT dht(DHT_PIN, DHT_TYPE);

// =====================================================
// WIFI MANAGER
// =====================================================

const char* AP_SSID = "Venus_Setup";

Preferences preferences;
WebServer server(80);

String savedSSID = "";
String savedPassword = "";

bool wifiConnected = false;

// =====================================================
// FIREBASE OBJECTS
// =====================================================

WiFiClientSecure ssl_client;

using AsyncClient = AsyncClientClass;

AsyncClient aClient(ssl_client);

UserAuth user_auth(API_KEY, USER_EMAIL, USER_PASSWORD);

FirebaseApp app;
RealtimeDatabase Database;

bool firebaseStarted = false;

// =====================================================
// SENSOR AND LED VARIABLES
// =====================================================

bool motionDetected = false;

bool manualLed1 = false;
bool manualLed2 = false;

bool led1State = false;
bool led2State = false;

bool previousMotion = false;
bool previousLed1 = false;
bool previousLed2 = false;

bool statusInitialized = false;

// =====================================================
// TIMERS
// =====================================================

unsigned long lastSensorUpload = 0;
unsigned long lastCommandCheck = 0;
unsigned long lastPirCheck = 0;

const unsigned long SENSOR_INTERVAL = 10000;
const unsigned long COMMAND_INTERVAL = 1000;
const unsigned long PIR_INTERVAL = 100;

// =====================================================
// FUNCTION DECLARATIONS
// =====================================================

void connectToWiFi();
void startAccessPoint();
void setupWebServer();
void handleRoot();
void handleSave();
void sendFile(String path);
void initializeFirebase();
void readPirSensor();
void checkManualCommands();
void applyLedOutputs();
void publishStatuses();
void uploadSensorData();
String getDateString();
String getTimeString();

// =====================================================
// WIFI CREDENTIAL STORAGE
// =====================================================

void loadWiFiCredentials() {
  preferences.begin("venus-wifi", true);

  savedSSID = preferences.getString("ssid", "");
  savedPassword = preferences.getString("password", "");

  preferences.end();
}

void saveWiFiCredentials(String ssid, String password) {
  preferences.begin("venus-wifi", false);

  preferences.putString("ssid", ssid);
  preferences.putString("password", password);

  preferences.end();
}

// =====================================================
// CONNECT TO SAVED WIFI
// =====================================================

void connectToWiFi() {
  loadWiFiCredentials();

  if (savedSSID.length() == 0) {
    Serial.println("[WIFI] No saved Wi-Fi credentials.");
    startAccessPoint();
    return;
  }

  Serial.println();
  Serial.println("[WIFI] Connecting to saved Wi-Fi...");

  WiFi.mode(WIFI_STA);
  WiFi.begin(savedSSID.c_str(), savedPassword.c_str());

  unsigned long startAttempt = millis();

  while (WiFi.status() != WL_CONNECTED &&
         millis() - startAttempt < 20000) {
    delay(500);
    Serial.print(".");
  }

  Serial.println();

  if (WiFi.status() == WL_CONNECTED) {
    wifiConnected = true;

    Serial.println("[WIFI] Connected!");
    Serial.print("[WIFI] ESP32 IP Address: ");
    Serial.println(WiFi.localIP());
  } else {
    Serial.println("[WIFI] Connection failed.");
    startAccessPoint();
  }
}

// =====================================================
// START WIFI ACCESS POINT
// =====================================================

void startAccessPoint() {
  wifiConnected = false;

  WiFi.disconnect(true);
  WiFi.mode(WIFI_AP);

  WiFi.softAP(AP_SSID);

  Serial.println();
  Serial.println("[WIFI] Access Point Started");
  Serial.print("[WIFI] Network Name: ");
  Serial.println(AP_SSID);
  Serial.print("[WIFI] Setup IP Address: ");
  Serial.println(WiFi.softAPIP());
}

// =====================================================
// WEB FILE SERVER
// =====================================================

void sendFile(String path) {
  if (!LittleFS.exists(path)) {
    server.send(404, "text/plain", "File not found: " + path);
    return;
  }

  String contentType = "text/plain";

  if (path.endsWith(".html")) {
    contentType = "text/html";
  } else if (path.endsWith(".css")) {
    contentType = "text/css";
  } else if (path.endsWith(".js")) {
    contentType = "application/javascript";
  } else if (path.endsWith(".png")) {
    contentType = "image/png";
  } else if (path.endsWith(".jpg")) {
    contentType = "image/jpeg";
  }

  File file = LittleFS.open(path, "r");

  server.streamFile(file, contentType);

  file.close();
}

void handleRoot() {
  if (WiFi.status() == WL_CONNECTED) {
    sendFile("/index.html");
  } else {
    sendFile("/wifi.html");
  }
}

// =====================================================
// SAVE WIFI CREDENTIALS
// =====================================================

void handleSave() {
  String ssid = server.arg("ssid");
  String password = server.arg("password");

  ssid.trim();

  if (ssid.length() == 0) {
    server.send(400, "text/plain", "Wi-Fi name is required.");
    return;
  }

  saveWiFiCredentials(ssid, password);

  server.send(
    200,
    "text/html",
    "<html><body style='background:#080b16;color:white;font-family:Arial;padding:30px'>"
    "<h2>Wi-Fi Saved!</h2>"
    "<p>The ESP32 is restarting and will connect to your Wi-Fi.</p>"
    "</body></html>"
  );

  delay(1500);
  ESP.restart();
}

// =====================================================
// SETUP WEB SERVER ROUTES
// =====================================================

void setupWebServer() {
  server.on("/", HTTP_GET, handleRoot);

  server.on("/index.html", HTTP_GET, []() {
    sendFile("/index.html");
  });

  server.on("/wifi.html", HTTP_GET, []() {
    sendFile("/wifi.html");
  });

  server.on("/style.css", HTTP_GET, []() {
    sendFile("/style.css");
  });

  server.on("/app.js", HTTP_GET, []() {
    sendFile("/app.js");
  });

  server.on("/save", HTTP_POST, handleSave);

  server.onNotFound([]() {
    server.send(404, "text/plain", "Page not found.");
  });

  server.begin();

  Serial.println("[WEB] Web server started.");
}

// =====================================================
// INITIALIZE FIREBASE
// =====================================================

void initializeFirebase() {
  if (WiFi.status() != WL_CONNECTED) {
    Serial.println("[FIREBASE] Wi-Fi is not connected.");
    return;
  }

  ssl_client.setInsecure();

  Serial.println("[FIREBASE] Initializing Firebase...");

  initializeApp(aClient, app, getAuth(user_auth));

  app.getApp<RealtimeDatabase>(Database);

  Database.url(DATABASE_URL);

  firebaseStarted = true;
}

// =====================================================
// PIR SENSOR
// =====================================================

void readPirSensor() {
  bool newMotionState = digitalRead(PIR_PIN) == HIGH;

  if (newMotionState != motionDetected) {
    motionDetected = newMotionState;

    Serial.print("[PIR] Motion: ");
    Serial.println(motionDetected ? "DETECTED" : "NO MOTION");

    applyLedOutputs();
  }
}

// =====================================================
// READ MANUAL LED COMMANDS FROM FIREBASE
// =====================================================

void checkManualCommands() {
  if (!firebaseStarted || !app.ready()) {
    return;
  }

  bool newManualLed1 =
    Database.get<bool>(aClient, "/LED_Control/LED1");

  if (aClient.lastError().code() == 0) {
    manualLed1 = newManualLed1;
  }

  bool newManualLed2 =
    Database.get<bool>(aClient, "/LED_Control/LED2");

  if (aClient.lastError().code() == 0) {
    manualLed2 = newManualLed2;
  }

  applyLedOutputs();
}

// =====================================================
// AUTOMATIC LED CONTROL
// =====================================================

void applyLedOutputs() {
  // Kapag may motion, parehong LED ay automatic ON.
  // Kapag walang motion, susunod ang LEDs sa manual controls.

  led1State = motionDetected || manualLed1;
  led2State = motionDetected || manualLed2;

  digitalWrite(LED1_PIN, led1State ? HIGH : LOW);
  digitalWrite(LED2_PIN, led2State ? HIGH : LOW);
}

// =====================================================
// PUBLISH PIR AND LED STATUS TO FIREBASE
// =====================================================

void publishStatuses() {
  if (!firebaseStarted || !app.ready()) {
    return;
  }

  if (!statusInitialized ||
      motionDetected != previousMotion ||
      led1State != previousLed1 ||
      led2State != previousLed2) {

    Database.set<bool>(
      aClient,
      "/Motion_Status/detected",
      motionDetected
    );

    Database.set<bool>(
      aClient,
      "/LED_Status/LED1",
      led1State
    );

    Database.set<bool>(
      aClient,
      "/LED_Status/LED2",
      led2State
    );

    previousMotion = motionDetected;
    previousLed1 = led1State;
    previousLed2 = led2State;

    statusInitialized = true;

    Serial.println("[FIREBASE] Motion and LED statuses updated.");
  }
}

// =====================================================
// DATE AND TIME
// =====================================================

String getDateString() {
  struct tm timeinfo;

  if (!getLocalTime(&timeinfo, 100)) {
    return "";
  }

  char buffer[15];

  strftime(buffer, sizeof(buffer), "%Y-%m-%d", &timeinfo);

  return String(buffer);
}

String getTimeString() {
  struct tm timeinfo;

  if (!getLocalTime(&timeinfo, 100)) {
    return "";
  }

  char buffer[15];

  // Gumamit ng hyphen sa time key para valid sa Firebase.
  strftime(buffer, sizeof(buffer), "%H-%M-%S", &timeinfo);

  return String(buffer);
}

// =====================================================
// UPLOAD DHT11 DATA TO FIREBASE
// =====================================================

void uploadSensorData() {
  if (!firebaseStarted || !app.ready()) {
    return;
  }

  float humidity = dht.readHumidity();
  float temperature = dht.readTemperature();

  if (isnan(humidity) || isnan(temperature)) {
    Serial.println("[DHT11] Failed to read sensor.");
    return;
  }

  Serial.print("[SENSOR] Temperature: ");
  Serial.print(temperature);
  Serial.print(" C | Humidity: ");
  Serial.print(humidity);
  Serial.println(" %");

  String date = getDateString();
  String time = getTimeString();

  if (date.length() == 0 || time.length() == 0) {
    Serial.println("[TIME] Waiting for NTP time synchronization.");
    return;
  }

  char path[100];

  snprintf(
    path,
    sizeof(path),
    "/ESP32_Data/%s/%s",
    date.c_str(),
    time.c_str()
  );

  char json[150];

  snprintf(
    json,
    sizeof(json),
    "{\"temperature\":%.1f,\"humidity\":%.1f}",
    temperature,
    humidity
  );

  bool success = Database.set<object_t>(
    aClient,
    path,
    object_t(json)
  );

  if (success) {
    Serial.println("[FIREBASE] Sensor data uploaded.");
  } else {
    Serial.print("[FIREBASE] Upload failed: ");
    Serial.println(aClient.lastError().message());
  }
}

// =====================================================
// SETUP
// =====================================================

void setup() {
  Serial.begin(115200);

  Serial.println();
  Serial.println("==================================");
  Serial.println(" VENUS ACTIVITY 7 MONITORING SYSTEM");
  Serial.println("==================================");

  pinMode(PIR_PIN, INPUT);

  pinMode(LED1_PIN, OUTPUT);
  pinMode(LED2_PIN, OUTPUT);

  digitalWrite(LED1_PIN, LOW);
  digitalWrite(LED2_PIN, LOW);

  dht.begin();

  // Start LittleFS
  if (!LittleFS.begin(true)) {
    Serial.println("[LITTLEFS] Mount failed.");
  } else {
    Serial.println("[LITTLEFS] Mounted successfully.");
  }

  // Connect to saved Wi-Fi or start setup AP.
  connectToWiFi();

  // Start web server.
  setupWebServer();

  if (WiFi.status() == WL_CONNECTED) {
    // Philippines time (UTC+8).
    configTime(
      8 * 3600,
      0,
      "pool.ntp.org",
      "time.google.com"
    );

    initializeFirebase();
  }

  // Apply initial PIR and LED states.
  motionDetected = digitalRead(PIR_PIN) == HIGH;

  applyLedOutputs();

  Serial.println("[SYSTEM] Setup complete.");
}

// =====================================================
// MAIN LOOP
// =====================================================

void loop() {
  server.handleClient();

  if (WiFi.status() == WL_CONNECTED) {
    if (firebaseStarted) {
      app.loop();
    }

    // Check PIR frequently for fast LED response.
    if (millis() - lastPirCheck >= PIR_INTERVAL) {
      lastPirCheck = millis();

      readPirSensor();
    }

    // Read manual LED commands.
    if (millis() - lastCommandCheck >= COMMAND_INTERVAL) {
      lastCommandCheck = millis();

      checkManualCommands();
    }

    // Upload motion and LED states.
    publishStatuses();

    // Upload temperature and humidity every 10 seconds.
    if (millis() - lastSensorUpload >= SENSOR_INTERVAL) {
      lastSensorUpload = millis();

      uploadSensorData();
    }
  }

  delay(5);
}