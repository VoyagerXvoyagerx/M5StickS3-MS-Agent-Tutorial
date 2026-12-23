// core.cpp — 《橘猫快递》WebAssembly 适配层（shared-core）
// 直接复用板端同一份纯 C++ 核心：catmail_pixel.h 会 include catmail_game.h。
// 不引入 Arduino / M5Unified，不改游戏逻辑与绘图；仅把固件里 CatMail.ino 做的
// “按键边沿 → pressA/pressB → update → render” 顺序原样搬到 step()。
//
// 构建目标：zig cc -target wasm32-wasi -mexec-model=reactor（无 imports，宿主先调 _initialize）
#include "catmail_pixel.h"

namespace {
catmail::Game        g;    // 对应 CatMail.ino 的 static Game g
catmail::FrameBuffer fb;   // 对应 CatMail.ino 的 static FrameBuffer fb
}

extern "C" {

// 复位关卡与运行状态（等价于 setup() 里的 initGame + 首帧 render）
void init(void) {
  catmail::initGame(g);
  catmail::render(fb, g);
}

// mask: bit0=A(1)、bit1=B(2)，表示“本帧出现按下沿”。
// 顺序与固件一致：先 A、再 B、然后 update、最后 render。
void step(int mask) {
  if (mask & 1) catmail::pressA(g);
  if (mask & 2) catmail::pressB(g);
  catmail::update(g);
  catmail::render(fb, g);
}

// RGB565 帧缓冲首地址（SCR_W*SCR_H 个 uint16_t，小端）
void* pixels(void) {
  return (void*)fb.data();
}

int state(void)  { return (int)g.state; }
int frame(void)  { return (int)g.frame; }
int camera(void) { return (int)g.camX; }
int footY(void)  { return (int)g.catY; }
int fish(void)   { return (int)g.fishCount; }
int score(void)  { return (int)g.score; }

} // extern "C"
