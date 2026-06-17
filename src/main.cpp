// 桌面 AI 机器人 - Wokwi 行为大脑原型
// 验证：眨眼表情 / 状态机 / 状态灯环 / 超声波防撞急停 / 按键切换
// 注意：语音(麦克风/喇叭/ASR/TTS)和摄像头无法在 Wokwi 仿真，需真机验证。
#include <Arduino.h>
#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>
#include <Adafruit_NeoPixel.h>

#define SCREEN_W 128
#define SCREEN_H 64
#define OLED_ADDR 0x3C
Adafruit_SSD1306 oled(SCREEN_W, SCREEN_H, &Wire, -1);

#define PIN_TRIG 5
#define PIN_ECHO 18
#define PIN_BTN  4
#define PIN_LED  15
#define NUM_LEDS 16
Adafruit_NeoPixel ring(NUM_LEDS, PIN_LED, NEO_GRB + NEO_KHZ800);

enum State { IDLE, LISTENING, THINKING, SPEAKING, ALERT };
State state = IDLE;

// 眨眼计时
unsigned long lastBlink = 0;
unsigned long nextBlinkGap = 3000;
bool blinking = false;
unsigned long blinkStart = 0;
const unsigned long BLINK_DUR = 140;

// 按键消抖
bool lastBtn = HIGH;
unsigned long lastBtnMs = 0;

// 测距
long distanceCm = 100;
unsigned long lastPing = 0;

// 说话嘴部动画
unsigned long lastAnim = 0;
int mouthFrame = 0;

void setup() {
  Serial.begin(115200);
  pinMode(PIN_TRIG, OUTPUT);
  pinMode(PIN_ECHO, INPUT);
  pinMode(PIN_BTN, INPUT_PULLUP);
  ring.begin();
  ring.setBrightness(40);
  if (!oled.begin(SSD1306_SWITCHCAPVCC, OLED_ADDR)) {
    Serial.println("OLED init failed");
    for (;;);
  }
  oled.clearDisplay();
  oled.display();
  randomSeed(micros());
}

long readDistance() {
  digitalWrite(PIN_TRIG, LOW);  delayMicroseconds(2);
  digitalWrite(PIN_TRIG, HIGH); delayMicroseconds(10);
  digitalWrite(PIN_TRIG, LOW);
  long dur = pulseIn(PIN_ECHO, HIGH, 30000);
  if (dur == 0) return 400;
  return dur * 0.034 / 2;
}

void setRing(uint8_t r, uint8_t g, uint8_t b) {
  for (int i = 0; i < NUM_LEDS; i++) ring.setPixelColor(i, ring.Color(r, g, b));
  ring.show();
}

// 画一只眼：睁眼=圆角矩形，闭眼=一条横线
void drawEye(int cx, int cy, bool closed, int w, int h) {
  if (closed) oled.fillRoundRect(cx - w / 2, cy - 2, w, 4, 2, SSD1306_WHITE);
  else        oled.fillRoundRect(cx - w / 2, cy - h / 2, w, h, 6, SSD1306_WHITE);
}

void drawFace() {
  oled.clearDisplay();
  oled.setTextSize(1);
  bool closed = blinking;
  int eyeW = 26, eyeH = 30, eyeY = 28, lx = 44, rx = 84;

  switch (state) {
    case IDLE:
      drawEye(lx, eyeY, closed, eyeW, eyeH);
      drawEye(rx, eyeY, closed, eyeW, eyeH);
      oled.drawLine(50, 52, 60, 57, SSD1306_WHITE);
      oled.drawLine(60, 57, 78, 57, SSD1306_WHITE);
      oled.drawLine(78, 57, 88, 52, SSD1306_WHITE);
      break;
    case LISTENING:
      drawEye(lx, eyeY, closed, eyeW + 4, eyeH + 6);
      drawEye(rx, eyeY, closed, eyeW + 4, eyeH + 6);
      break;
    case THINKING:
      drawEye(lx + 4, eyeY - 4, false, eyeW, eyeH - 6);
      drawEye(rx + 4, eyeY - 4, false, eyeW, eyeH - 6);
      for (int i = 0; i < 3; i++) oled.fillCircle(96 + i * 8, 12, 2, SSD1306_WHITE);
      break;
    case SPEAKING:
      drawEye(lx, eyeY - 2, false, eyeW, eyeH - 4);
      drawEye(rx, eyeY - 2, false, eyeW, eyeH - 4);
      { int mh = 4 + mouthFrame * 5;
        oled.fillRoundRect(54, 50 - mh / 2, 20, mh, 3, SSD1306_WHITE); }
      break;
    case ALERT:
      drawEye(lx, eyeY, false, eyeW - 6, eyeH + 4);
      drawEye(rx, eyeY, false, eyeW - 6, eyeH + 4);
      oled.setTextSize(2);
      oled.setTextColor(SSD1306_WHITE);
      oled.setCursor(100, 20);
      oled.print("!");
      break;
  }
  oled.display();
}

void loop() {
  unsigned long now = millis();

  // 按键：循环切换 待机/聆听/思考/说话
  bool b = digitalRead(PIN_BTN);
  if (lastBtn == HIGH && b == LOW && now - lastBtnMs > 200) {
    state = (State)((state + 1) % 4);
    lastBtnMs = now;
  }
  lastBtn = b;

  // 超声波：近距离触发急停（模拟防撞/防跌落反射）
  if (now - lastPing > 200) { distanceCm = readDistance(); lastPing = now; }
  if (distanceCm < 15)            state = ALERT;
  else if (state == ALERT)        state = IDLE;

  // 眨眼调度
  if (!blinking && now - lastBlink > nextBlinkGap) { blinking = true; blinkStart = now; }
  if (blinking && now - blinkStart > BLINK_DUR) {
    blinking = false; lastBlink = now; nextBlinkGap = random(2000, 5000);
  }

  // 说话嘴部动画
  if (state == SPEAKING && now - lastAnim > 120) { mouthFrame = (mouthFrame + 1) % 4; lastAnim = now; }

  // 状态灯环颜色
  switch (state) {
    case IDLE:      setRing(0, 40, 30); break;  // 静默青
    case LISTENING: setRing(0, 60, 80); break;  // 蓝
    case THINKING:  setRing(70, 50, 0); break;  // 琥珀
    case SPEAKING:  setRing(0, 80, 40); break;  // 绿
    case ALERT:     setRing(90, 0, 0);  break;  // 红
  }

  drawFace();
  delay(20);
}
