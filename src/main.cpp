#include <Arduino.h>

void setup() {
  Serial.begin(115200);
  Serial.println("ESP32 Robot Sim 初始化完成！");

  // 初始化代码写在这里
}

void loop() {
  // 主循环代码写在这里
  Serial.println("Hello from ESP32!");
  delay(1000);
}
