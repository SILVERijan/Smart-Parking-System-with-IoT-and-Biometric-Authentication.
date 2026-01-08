    #include <ESP32Servo.h>
#include <Wire.h>
#include <hd44780.h>
#include <hd44780ioClass/hd44780_I2Cexp.h>
#include <Adafruit_Fingerprint.h>
#include <EEPROM.h>
#include <WiFi.h>
#include <HTTPClient.h>

// WiFi credentials
const char* ssid = "IOT TEAM 3";
const char* password = "IOT3ABCD";

// API URLs
const char* updateEntryURL = "http://100.64.223.30/smart_parking_system/update_entry.php";
const char* updateExitURL = "http://100.64.223.30/smart_parking_system/update_exit.php";
const char* updateSlotsURL = "http://100.64.223.30/smart_parking_system/update_slots.php";

// Declaring the object for servo motor, lcd, fingerprint sensor
Servo servoEntry, servoExit;
hd44780_I2Cexp lcd;
HardwareSerial mySerial(2);  // Define hardware serial for ESP32

Adafruit_Fingerprint finger = Adafruit_Fingerprint(&mySerial);

bool userEntered[128] = { false };  // Track if a user has entered or not (supports up to 128 users)
unsigned long entryTimes[128];      // Array to store entry times for each user
unsigned long exitTimes[128];       // Array to store exit times for each user

// Define the LCD geometry
const int lcd_cols = 20;
const int lcd_rows = 4;

// Define the pin for servo motor, LED light, and IR sensor for entry and exit
const int entryServoPin = 12;
const int exitServoPin = 14;
const int entrySensorPin = 5;
const int exitSensorPin = 4;
const int entryGreen = 32;
const int exitGreen = 33;
const int entryRed = 25;
const int exitRed = 26;

// Declare capacity of parking
int parkingSlot = 5;

void connectToWiFi() {
  
  Serial.print("Connecting to WiFi...");
  lcd.setCursor(2, 1);
  lcd.print("Connecting to Wifi...");
  delay(1000);
  lcd.clear();
  WiFi.begin(ssid, password);
  while (WiFi.status() != WL_CONNECTED) {
    delay(1000);
    Serial.print(".");
  }
  Serial.println("Connected!");
  lcd.setCursor(2, 1);
  lcd.print("Connected");
  delay(1000);
  lcd.clear();
}

void setup() {
  Serial.begin(115200);
  mySerial.begin(57600, SERIAL_8N1, 16, 17);  // Initialize hardware serial
  Serial.println("Initializing...");

  // Initialize LCD
  lcd.begin(lcd_cols, lcd_rows);
  lcd.backlight();
  lcd.setCursor(2, 1);
  lcd.print("Initializing...");
  delay(1000);
  lcd.clear();

  // Attach servo motors
  servoEntry.attach(entryServoPin);
  servoExit.attach(exitServoPin);

  // Set initial servo positions to closed and testing
  Serial.println("Testing Servo Motors");
  lcd.setCursor(0, 1);
  lcd.print("Testing Servo Motors");
  delay(2000);
  servoEntry.write(90);
  servoExit.write(0);
  delay(1000);
  servoEntry.write(0);
  servoExit.write(90);
  lcd.clear();

  // Set IR sensor pin modes
  pinMode(entrySensorPin, INPUT);
  pinMode(exitSensorPin, INPUT);

  // Set LED pin modes and testing
  pinMode(entryGreen, OUTPUT);
  pinMode(exitGreen, OUTPUT);
  pinMode(entryRed, OUTPUT);
  pinMode(exitRed, OUTPUT);
  Serial.println("Testing LED Lights");
  lcd.setCursor(0, 1);
  lcd.print("Testing LED Lights");
  digitalWrite(entryGreen, HIGH);
  digitalWrite(exitGreen, HIGH);
  delay(1000);
  digitalWrite(entryGreen, LOW);
  digitalWrite(exitGreen, LOW);
  digitalWrite(entryRed, HIGH);
  digitalWrite(exitRed, HIGH);
  delay(1000);
  digitalWrite(entryRed, LOW);
  digitalWrite(exitRed, LOW);
  lcd.clear();
  lcd.setCursor(2, 1);
  lcd.print("Welcome To");
  lcd.setCursor(0, 2);
  lcd.print("Happy Parking");
  lcd.setCursor(2, 3);
  lcd.print("Facility");
  delay(2000);
  lcd.clear();

  // Initialize fingerprint sensor
  finger.begin(57600);
  Serial.println("Initializing fingerprint sensor...");
  if (finger.verifyPassword()) {
    Serial.println("Fingerprint sensor found!");
  } else {
    Serial.println("Fingerprint sensor not found :(");
    while (1) {
      delay(1);
    }
  }

  // Initialize EEPROM to store user entered states
  EEPROM.begin(512);  // Start EEPROM with 512 bytes

  // Connect to WiFi
  connectToWiFi();
}

// Get the next available user ID
int getNextAvailableID() {
  for (int i = 0; i < 128; i++) {
    if (!userEntered[i]) {
      return i;  // Return the first available ID
    }
  }
  return -1;  // Return -1 if all IDs are occupied
}

// Function to enroll fingerprint and store in EEPROM
bool enrollFingerprint(int id) {
  lcd.clear();
  lcd.setCursor(3, 2);
  lcd.print("Place Finger");
  while (finger.getImage() != FINGERPRINT_OK)
    ;

  if (finger.image2Tz(1) != FINGERPRINT_OK) {
    lcd.clear();
    lcd.setCursor(3, 2);
    lcd.print("Error in Step 1");
    return false;
  }

  lcd.clear();
  lcd.setCursor(3, 2);
  lcd.print("Remove Finger");
  delay(2000);

  lcd.clear();
  lcd.setCursor(3, 2);
  lcd.print("Place Same Finger");
  while (finger.getImage() != FINGERPRINT_OK);

  if (finger.image2Tz(2) != FINGERPRINT_OK) {
    lcd.clear();
    lcd.setCursor(3 ,2);
    lcd.print("Error in Step 2");
    return false;
  }

  if (finger.createModel() != FINGERPRINT_OK) {
    lcd.clear();
    lcd.setCursor(3, 2);
    lcd.print("Model Creation Fail");
    return false;
  }

  if (finger.storeModel(id) != FINGERPRINT_OK) {
    lcd.clear();
    lcd.setCursor(3, 2);
    lcd.print("Store Model Failed");
    return false;
  }

  lcd.clear();
  lcd.setCursor(3, 2);
  lcd.print("Enroll Success");
  // Show the user's ID on LCD after successful enrollment
  lcd.setCursor(0, 1);  // Move cursor to the second line
  lcd.print("User ID: ");
  lcd.print(id);  // Display the enrolled user ID
  delay(2000);    // Wait for 2 seconds before moving to the next step

  return true;
}

// Function to load the entry status of a specific user from EEPROM
bool loadUserState(int id) {
  int address = id * sizeof(bool);   // Calculate address based on fingerprint ID
  return EEPROM.read(address) == 1;  // Read from EEPROM (1 means entered)
}

// Function to save the entry status of a specific user to EEPROM
void saveUserState(int id, bool entered) {
  int address = id * sizeof(bool);         // Calculate address based on fingerprint ID
  EEPROM.write(address, entered ? 1 : 0);  // Save to EEPROM (1 for entered, 0 for not)
  EEPROM.commit();                         // Commit the changes to EEPROM
}

int getFingerprintID() {
  lcd.clear();
  lcd.setCursor(3, 2);
  lcd.print("Place Finger");
  while (finger.getImage() != FINGERPRINT_OK)
    ;

  int result = finger.image2Tz();
  if (result != FINGERPRINT_OK) {
    lcd.clear();
    lcd.print("Image Error");
    lcd.setCursor(0, 1);
    lcd.print("Try Again");
    delay(2000);
    return -1;  // Return -1 in case of error
  }

  result = finger.fingerSearch();
  if (result != FINGERPRINT_OK) {
    lcd.clear();
    lcd.setCursor(0, 2);
    lcd.print("Register Fingerprint");
    delay(2000);
    return -1;  // Return -1 if no match is found
  }

  // Ensure fingerprint ID is not negative before proceeding
  int id = finger.fingerID;
  if (id < 0) {
    lcd.clear();
    lcd.setCursor(0, 2);
    lcd.print("Invalid Fingerprint ID");
    delay(2000);
    return -1;  // Return -1 for invalid ID
  }

  return id;  // Return valid fingerprint ID
}


unsigned long calculateParkingFee(unsigned long entryTime, unsigned long exitTime) {
  // Calculate the duration in seconds
  unsigned long duration = (exitTime - entryTime) / 1000;
  // Calculate the fee at 5 Rupees per second
  unsigned long fee = duration * 5;
  return fee;
}

void updateEntryInDatabase(int userId, unsigned long entryTime) {
  if (WiFi.status() == WL_CONNECTED) {
    HTTPClient http;
    String url = String(updateEntryURL) + "?user_id=" + String(userId) + "&entry_time=" + String(entryTime);
    http.begin(url);
    int httpCode = http.GET();
    Serial.print("HTTP Code: ");
    Serial.println(httpCode);
    if (httpCode > 0) {
      String payload = http.getString();
      Serial.println("Response: " + payload);
    } else {
      Serial.println("HTTP Request failed!");
    }
    http.end();
  }
}

void updateExitInDatabase(int userId, unsigned long exitTime, unsigned long fee) {
  if (WiFi.status() == WL_CONNECTED) {
    HTTPClient http;
    String url = String(updateExitURL) + "?user_id=" + String(userId) + "&exit_time=" + String(exitTime) + "&fee=" + String(fee);
    http.begin(url);
    int httpCode = http.GET();
    Serial.print("HTTP Code: ");
    Serial.println(httpCode);
    if (httpCode > 0) {
      String payload = http.getString();
      Serial.println("Response: " + payload);
    } else {
      Serial.println("HTTP Request failed!");
    }
    http.end();
  }
}

void updateParkingSlotsInDatabase(int slots) {
  if (WiFi.status() == WL_CONNECTED) {
    HTTPClient http;
    String url = String(updateSlotsURL) + "?slots=" + String(slots);
    http.begin(url);
    int httpCode = http.GET();
    http.end();
  }
}

void handleEntry() {
  lcd.clear();
  lcd.setCursor(3, 2);
  lcd.print("Place Finger");
  delay(1000);

  int id = getFingerprintID();

  if (id >= 0 && !userEntered[id]) {
    userEntered[id] = true;
    entryTimes[id] = millis();
    parkingSlot--;

    updateEntryInDatabase(id, entryTimes[id]);
    updateParkingSlotsInDatabase(parkingSlot);

    lcd.clear();
    lcd.print("Access Granted");
    lcd.setCursor(2, 1);
    lcd.print("Vehicle Entered");
    servoEntry.write(90);  // Open entry gate
    delay(5000);
    servoEntry.write(0);  // Close gate
    digitalWrite(exitRed, LOW);
    digitalWrite(entryRed, LOW);
    digitalWrite(entryGreen, HIGH);
    digitalWrite(exitGreen, HIGH);
    lcd.clear();

  } else if (id == -1) {  // User not recognized
    lcd.clear();
    lcd.setCursor(3, 2);
    lcd.print("New User? Enroll!");
    delay(2000);

    // Get the next available ID
    int newID = getNextAvailableID();
    if (newID != -1) {
      if (enrollFingerprint(newID)) {  // Enrollment successful
        userEntered[newID] = true;     // Mark user as entered
        entryTimes[newID] = millis();  // Store entry time
        parkingSlot--;                 // Decrement parking slot count
        lcd.clear();
        lcd.print("Register Success");
        lcd.setCursor(2, 1);
        lcd.print("Vehicle Entered");
        servoEntry.write(90);  // Open entry gate
        delay(5000);
        servoEntry.write(0);  // Close gate
        updateEntryInDatabase(id, entryTimes[id]);
        updateParkingSlotsInDatabase(parkingSlot);
        digitalWrite(exitRed, LOW);
        digitalWrite(entryRed, LOW);
        digitalWrite(entryGreen, HIGH);
        digitalWrite(exitGreen, HIGH);
        lcd.clear();
      } else {
        lcd.clear();
        lcd.print("Enroll Failed");
      }
    } else {
      lcd.clear();
      lcd.print("Parking Full");
      digitalWrite(exitRed, HIGH);
      digitalWrite(entryRed, HIGH);
      digitalWrite(entryGreen, LOW);
      digitalWrite(exitGreen, LOW);
    }
  } else if (userEntered[id]) {  // User already entered
    lcd.clear();
    lcd.setCursor(3, 2);
    lcd.print("Already Inside");
  } else {
    lcd.clear();
    lcd.setCursor(3, 2);
    lcd.print("Access Denied");
  }
}

void handleExit() {
  lcd.clear();
  lcd.setCursor(3, 2);
  lcd.print("Place Finger");
  delay(1000);

  int id = getFingerprintID();

  if (id >= 0 && userEntered[id]) {
    userEntered[id] = false;
    exitTimes[id] = millis();
    parkingSlot++;

    unsigned long fee = calculateParkingFee(entryTimes[id], exitTimes[id]);

    updateExitInDatabase(id, exitTimes[id], fee);
    updateParkingSlotsInDatabase(parkingSlot);

    lcd.clear();
    lcd.setCursor(4, 0);
    lcd.print("Exit Success");
    lcd.setCursor(0, 1);
    lcd.print("Fee: ");
    lcd.print(fee);
    lcd.print(" Rs");
    lcd.setCursor(2, 2);
    lcd.print("See You Soon!");
    servoExit.write(0);
    delay(5000);
    servoExit.write(90);
    digitalWrite(exitRed, LOW);
    digitalWrite(entryRed, LOW);
    digitalWrite(entryGreen, HIGH);
    digitalWrite(exitGreen, HIGH);
    lcd.clear();
  }
}

void loop() {
  if (digitalRead(entrySensorPin) == LOW) {
    digitalWrite(exitRed, HIGH);
    digitalWrite(entryRed, HIGH);
    digitalWrite(entryGreen, LOW);
    digitalWrite(exitGreen, LOW);
    if (parkingSlot > 0) {
      handleEntry();
    } else {
      lcd.clear();
      lcd.print("Parking Full");
    }
  }

  if (digitalRead(exitSensorPin) == LOW && parkingSlot < 5) {
    digitalWrite(exitRed, HIGH);
    digitalWrite(entryRed, HIGH);
    digitalWrite(entryGreen, LOW);
    digitalWrite(exitGreen, LOW);
    handleExit();
  }

  if (parkingSlot == 0) {
    lcd.setCursor(2, 0);
    lcd.print("PARKING FULL");
    digitalWrite(exitRed, HIGH);
    digitalWrite(entryRed, HIGH);
    digitalWrite(entryGreen, LOW);
    digitalWrite(exitGreen, LOW);
    
  } else {
    lcd.setCursor(0, 0);
    lcd.print("Parking Slots: ");
    lcd.print(parkingSlot);
    digitalWrite(exitRed, LOW);
    digitalWrite(entryRed, LOW);
    digitalWrite(entryGreen, HIGH);
    digitalWrite(exitGreen, HIGH);
    
  }
}