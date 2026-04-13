#include <WiFi.h>
#include <PubSubClient.h>

// =========================================================================
// 1. CAU HINH MANG VA THINGSBOARD (Ngai can thay doi cac thong so nay)
// =========================================================================
const char* ssid = "P606";        // Ten mang WiFi
const char* password = "88888888";        // Mat khau WiFi

#define TOKEN "mFE8QSsxc1BsEEUpllas"          // Copy tu ThingsBoard (Thiet bi Weather_Station_01)
const char* mqtt_server = "thingsboard.cloud";
// =========================================================================
// 2. CAU HINH UART CHO ESP32 (Giao tiep voi STM32)
// =========================================================================
#define RXD2 16  // Chan RX2 cua ESP32 noi voi TX (PA9) cua STM32
#define TXD2 17  // Chan TX2 cua ESP32 (Khong bat buoc noi neu chi nhan 1 chieu)

WiFiClient espClient;
PubSubClient client(espClient);

void setup_wifi() {
  delay(10);
  Serial.println();
  Serial.print("Dang ket noi WiFi: ");
  Serial.println(ssid);

  WiFi.begin(ssid, password);

  while (WiFi.status() != WL_CONNECTED) {
    delay(500);
    Serial.print(".");
  }

  Serial.println("");
  Serial.println("WiFi da ket noi thanh cong!");
  Serial.print("IP Address: ");
  Serial.println(WiFi.localIP());
}

void reconnect() {
  // Lap lai cho den khi ket noi duoc voi ThingsBoard
  while (!client.connected()) {
    Serial.print("Dang ket noi den ThingsBoard MQTT...");
    
    // Ket noi voi Username chinh la Access Token
    if (client.connect("ESP32_Weather_Node", TOKEN, NULL)) {
      Serial.println(" Thanh cong!");
    } else {
      Serial.print(" That bai, ma loi rc=");
      Serial.print(client.state());
      Serial.println(" Thu lai sau 5 giay");
      delay(5000);
    }
  }
}

void setup() {
  // Khoi tao Serial de Debug tren may tinh
  Serial.begin(115200);
  
  // Khoi tao Serial2 de nhan du lieu tu STM32
  Serial2.begin(115200, SERIAL_8N1, RXD2, TXD2);

  // Ket noi WiFi va cau hinh MQTT Server
  setup_wifi();
  client.setServer(mqtt_server, 1883);
}

void loop() {
  // Duy tri ket noi voi ThingsBoard
  if (!client.connected()) {
    reconnect();
  }
  client.loop();

  // Kiem tra xem co du lieu tu STM32 gui sang khong
  if (Serial2.available()) {
    // Doc toan bo chuoi den khi gap ky tu xuong dong '\n'
    String jsonString = Serial2.readStringUntil('\n');
    jsonString.trim(); // Xoa cac khoang trang hoac ky tu thua o 2 dau

    // Kiem tra so bo xem co dung la chuoi JSON khong (bat dau bang dau '{')
    if (jsonString.length() > 0 && jsonString.startsWith("{")) {
      
      // In ra man hinh may tinh de Ngai theo doi
      Serial.print("Nhan tu STM32: ");
      Serial.println(jsonString);

      // Day truc tiep chuoi JSON len ThingsBoard qua MQTT
      // Chu de (Topic) mac dinh cua ThingsBoard de nhan Telemetry la: v1/devices/me/telemetry
      client.publish("v1/devices/me/telemetry", jsonString.c_str());
      
      Serial.println("Da day len Cloud ThingsBoard!");
    }
  }
}