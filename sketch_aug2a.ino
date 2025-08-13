#include <WiFi.h>
#include <WiFiUdp.h>
#include <NTPClient.h>
#include <FirebaseESP32.h>
#include <Key.h>
#include <Keypad.h>

// Thông tin WiFi
const char* ssid = "OPPO A31";
const char* password = "12345688";

// Thông tin Firebase
#define API_KEY "AIzaSyD0_f0cW0k1YHeu5bQbzjS74Z7gU3nC2P0"
#define DATABASE_URL "https://smartkey-14825-default-rtdb.firebaseio.com/"

#define USER_EMAIL "lam9k5@gmail.com"
#define USER_PASSWORD "nguyentunglam"

// Firebase objects
FirebaseData fbdo;
FirebaseAuth auth;
FirebaseConfig config;

// Thời gian thực
WiFiUDP ntpUDP;
NTPClient timeClient(ntpUDP, "pool.ntp.org", 7 * 3600); // GMT+7

// Bàn phím ma trận 4x4
const byte ROWS = 4;
const byte COLS = 4;
char keys[ROWS][COLS] = {
  {'1','2','3','A'},
  {'4','5','6','B'},
  {'7','8','9','C'},
  {'*','0','#','D'}
};
byte rowPins[ROWS] = {4, 5, 18, 19};
byte colPins[COLS] = {21, 22, 23, 25};
Keypad keypad = Keypad(makeKeymap(keys), rowPins, colPins, ROWS, COLS);

// Các chân và biến dùng
const int ledBuzzer = 26;
const int relayPin = 27;
String inputPassword = "";
String correctPassword = "123";  // Mặc định nếu không đọc được từ Firebase
int count = 0;

// Hàm lấy thời gian hiện tại dạng chuỗi
String getCurrentTime() {
  timeClient.update();
  time_t rawTime = timeClient.getEpochTime();

  struct tm * timeInfo = localtime(&rawTime);
  char buffer[25];
  sprintf(buffer, "%02d/%02d/%04d %02d:%02d:%02d",
          timeInfo->tm_mday, timeInfo->tm_mon + 1, timeInfo->tm_year + 1900,
          timeInfo->tm_hour, timeInfo->tm_min, timeInfo->tm_sec);
  return String(buffer);
}

void setup() {
  Serial.begin(115200);
  pinMode(relayPin, OUTPUT);
  pinMode(ledBuzzer, OUTPUT);
  digitalWrite(relayPin, HIGH); // Ban đầu tắt relay

  // Kết nối WiFi
  WiFi.begin(ssid, password);
  Serial.print("Đang kết nối WiFi");
  while (WiFi.status() != WL_CONNECTED) {
    delay(500);
    Serial.print(".");
  }
  Serial.println("\nWiFi đã kết nối");

  // Khởi động NTP
  timeClient.begin();

  // Cấu hình Firebase
  config.api_key = API_KEY;
  config.database_url = DATABASE_URL;
  auth.user.email = USER_EMAIL;
  auth.user.password = USER_PASSWORD;

  Firebase.begin(&config, &auth);
  Firebase.reconnectWiFi(true);

  // Đọc mật khẩu từ Firebase
  if (Firebase.RTDB.getString(&fbdo, "/password")) {
    correctPassword = fbdo.stringData();
    Serial.print("Mật khẩu từ Firebase: ");
    Serial.println(correctPassword);
  } else {
    Serial.println("Không đọc được password từ Firebase. Dùng mặc định.");
  }
}

void loop() {
  char key = keypad.getKey();

  if (key) {
    Serial.print("Phím nhấn: ");
    Serial.println(key);

    if (key == '#') {
      String now = getCurrentTime();

      if (inputPassword == correctPassword) {
        Serial.println("Đúng mật khẩu -> Mở cửa");
        digitalWrite(relayPin, LOW); // Mở cửa (ON)

        Firebase.RTDB.setString(&fbdo, "/doorState", "OPEN");
        Firebase.RTDB.setString(&fbdo, "/lastOpen/time", now);
        Firebase.RTDB.setString(&fbdo, "/lastOpen/password", inputPassword);

        count = 0; // Reset đếm sai
      } else {
        Serial.println("Sai mật khẩu -> Đóng cửa");
        digitalWrite(relayPin, HIGH);
        count++;

        Firebase.RTDB.setString(&fbdo, "/doorState", "CLOSED");
        Firebase.RTDB.setInt(&fbdo, "/failCount", count);
        Firebase.RTDB.setString(&fbdo, "/lastWrongPassword/time", now);
        Firebase.RTDB.setString(&fbdo, "/lastWrongPassword/password", inputPassword);

        if (count >= 5) {
          digitalWrite(ledBuzzer, HIGH);
          delay(5000);
          digitalWrite(ledBuzzer, LOW);
        }
      }

      inputPassword = "";  // Reset
    } else if (key == '*') {
      inputPassword = "";
      Serial.println("Xóa mật khẩu nhập");
    } else {
      inputPassword += key;
    }
  }
}
