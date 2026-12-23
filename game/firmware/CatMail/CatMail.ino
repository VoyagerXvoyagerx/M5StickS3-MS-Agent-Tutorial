// CatMail.ino — 《橘猫快递》M5StickS3 固件入口
// 游戏逻辑与像素绘图全部在纯 C++ 头文件里（catmail_game.h / catmail_pixel.h），
// 本文件只负责：显示初始化、按键映射、30fps 主循环、串口状态上报。
#include <M5Unified.h>
#include "catmail_pixel.h"

using namespace catmail;

static Game        g;
static FrameBuffer fb;

void pushFrame();

static const uint32_t FRAME_MS   = 1000 / 30;  // 每秒 30 帧
static const uint32_t REPORT_MS  = 2000;       // 每 2 秒打印一次状态

void setup() {
  auto cfg = M5.config();
  cfg.serial_baudrate = 115200;
  M5.begin(cfg);

  // 横屏 240x135
  M5.Display.setRotation(1);
  M5.Display.setBrightness(160);

  Serial.println("CatMail boot");
  Serial.printf("screen=%dx%d rot=%d\n",
                (int)M5.Display.width(), (int)M5.Display.height(),
                (int)M5.Display.getRotation());

  initGame(g);
  render(fb, g);
  pushFrame();
}

// RGB565 帧缓冲 → 屏幕（大端字节序，pushImage 不做交换）
void pushFrame() {
  M5.Display.startWrite();
  M5.Display.pushImage(0, 0, SCR_W, SCR_H, (const lgfx::rgb565_t*)fb.data());
  M5.Display.endWrite();
}

void loop() {
  static uint32_t lastFrame  = 0;
  static uint32_t lastReport = 0;
  static uint8_t  prevA      = 0;
  static uint8_t  prevB      = 0;

  M5.update();

  uint32_t now = millis();
  if (now - lastFrame < FRAME_MS) return;
  lastFrame = now;

  // ---- 按键（按下沿触发）----
  uint8_t a = M5.BtnA.isPressed() ? 1 : 0;
  uint8_t b = M5.BtnB.isPressed() ? 1 : 0;
  if (a && !prevA) pressA(g);
  if (b && !prevB) pressB(g);
  prevA = a; prevB = b;

  update(g);
  render(fb, g);
  pushFrame();

  // ---- 每 2 秒串口上报状态与帧数 ----
  if (now - lastReport >= REPORT_MS) {
    lastReport = now;
    Serial.printf("CATMAIL st=%s frame=%ld fish=%d/%d score=%d deaths=%d foot=%ld hint=%ld jump=%dpx apex=%dpx air=%d\n",
                  stateName(g.state), (long)g.frame,
                  (int)g.fishCount, (int)g.fishTotal, (int)g.score, (int)g.deaths,
                  (long)(g.camX + CAT_X), (long)g.hintTimer,
                  JUMP_DIST, JUMP_APEX, AIR_FRAMES);
  }
}
