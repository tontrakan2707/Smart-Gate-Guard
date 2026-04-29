#include <WiFi.h>
#include <HTTPClient.h>
#include <Wire.h>
#include <Adafruit_MPU6050.h>
#include <Adafruit_Sensor.h>

// --- 1. ตั้งค่า Network & Google Script ---
const char* ssid = "Superson_2.4G";      
const char* password = "sonman2547";              
const char* scriptUrl = "https://script.google.com/macros/s/AKfycbz4SX7PvzXqOjld1AMglTsz0_4-SP105vZglp7ouCjgya30fAabKrL-qA1uQpHnyQoE/exec";

// --- 2. กำหนดขา Pin ---
#define TRIG_PIN 5
#define ECHO_PIN 18
#define LED_PIN 2

Adafruit_MPU6050 mpu;

unsigned long lastSendTime = 0;
const unsigned long sendInterval = 5000; // ส่งทุกๆ 10 วินาที

// ---------------------------------------------------------
// ฟังก์ชันอ่านค่า Ultrasonic
// ---------------------------------------------------------
float getDistance() {
  digitalWrite(TRIG_PIN, LOW);
  delayMicroseconds(2);
  digitalWrite(TRIG_PIN, HIGH);
  delayMicroseconds(10);
  digitalWrite(TRIG_PIN, LOW);

  unsigned long maxTimeout = 25000; 
  unsigned long waitStart = micros();
  
  while(digitalRead(ECHO_PIN) == LOW) {
    if(micros() - waitStart > maxTimeout) return 999.0; 
  }
  
  unsigned long echoStart = micros();
  while(digitalRead(ECHO_PIN) == HIGH) {
    if(micros() - echoStart > maxTimeout) return 999.0; 
  }
  
  unsigned long duration = micros() - echoStart;
  return duration * 0.034 / 2.0;
}

// ---------------------------------------------------------
// ฟังก์ชันส่งข้อมูลไปยัง Google Sheets
// ---------------------------------------------------------
void sendDataToSheet(float dist, float vib) {
  if (WiFi.status() == WL_CONNECTED) {
    HTTPClient http;
    
    http.begin(scriptUrl);
    http.setFollowRedirects(HTTPC_STRICT_FOLLOW_REDIRECTS);
    http.addHeader("Content-Type", "application/json");

    String jsonPayload = "{\"distance\":" + String(dist) + ", \"vibration\":" + String(vib) + "}";
    
    Serial.println("📡 กำลังส่งข้อมูลขึ้น Google Cloud...");
    
    int httpCode = http.POST(jsonPayload); 
    
    if (httpCode > 0) {
      String response = http.getString(); 
      Serial.printf("✅ HTTP Response: %d | Message from Google: %s\n", httpCode, response.c_str());
    } else {
      Serial.printf("❌ ผิดพลาด! Error: %s\n", http.errorToString(httpCode).c_str());
    }
    // ----------------------------

    http.end();
  } else {
    Serial.println("🌐 WiFi หลุด! กำลังพยายามเชื่อมต่อใหม่...");
    WiFi.begin(ssid, password);
  }
}

// ---------------------------------------------------------
// Setup
// ---------------------------------------------------------
void setup() {
  Serial.begin(115200);
  
  pinMode(TRIG_PIN, OUTPUT);
  pinMode(ECHO_PIN, INPUT);
  pinMode(LED_PIN, OUTPUT);

  // เริ่มต้น WiFi
  WiFi.begin(ssid, password);
  Serial.print("Connecting to WiFi");
  while (WiFi.status() != WL_CONNECTED) {
    delay(500);
    Serial.print(".");
  }
  Serial.println("\n✅ WiFi Connected!");

  // เริ่มต้น I2C และ MPU6050 พร้อมระบบป้องกันค้าง
  Wire.begin();
  Wire.setClock(400000);
  Wire.setTimeOut(100); 

  if (!mpu.begin()) {
    Serial.println("⚠️ ไม่พบ MPU6050 (เช็กสาย D21, D22)");
  } else {
    mpu.setAccelerometerRange(MPU6050_RANGE_8_G);
    Serial.println("✅ MPU6050 Ready!");
  }
  
  Serial.println("--- Smart Gate Guard Online ---");
}

// ---------------------------------------------------------
// Loop
// ---------------------------------------------------------
void loop() {
  // 1. อ่านค่าระยะทาง
  float distance = getDistance();
  
  // 2. อ่านค่าแรงสั่นสะเทือน (แบบรวม 3 แกน)
  sensors_event_t a, g, temp;
  float totalAccel = 0;
  if (mpu.getEvent(&a, &g, &temp)) {
    // คำนวณแรงรวมลบแรงโน้มถ่วงโลก
    totalAccel = sqrt(sq(a.acceleration.x) + sq(a.acceleration.y) + sq(a.acceleration.z)) - 9.8;
  }

  // 3. แสดงผลใน Serial Monitor (เช็กตรงนี้ว่าเลขขยับไหมตอนเขย่า)
  Serial.print("📏 Dist: "); Serial.print(distance);
  Serial.print(" | 🫨 Accel Net: "); Serial.println(totalAccel);

  // 4. ลอจิกส่งด่วน (Instant Alert) - ปรับเหลือ 2.0 ให้ไวขึ้น
  static unsigned long lastPrioritySend = 0; 
  if (abs(totalAccel) > 2.0 && (millis() - lastPrioritySend > 3000)) {
    Serial.println("🚨 [PRIORITY] ตรวจพบการสั่นสะเทือน! กำลังส่งด่วน...");
    sendDataToSheet(distance, totalAccel); 
    lastPrioritySend = millis();            
    lastSendTime = millis();                
  }

  // 5. ลอจิกส่งปกติ (ทุก 5 วินาที)
  if (millis() - lastSendTime > sendInterval) {
    Serial.println("📊 [PERIODIC] ส่งข้อมูลปกติ...");
    sendDataToSheet(distance, totalAccel);
    lastSendTime = millis();
  }

  // 6. ลอจิกควบคุมไฟ LED
  if (distance > 0 && distance < 50.0) {
    digitalWrite(LED_PIN, HIGH);
  } else {
    digitalWrite(LED_PIN, LOW);
  }
  

  delay(200); 
}