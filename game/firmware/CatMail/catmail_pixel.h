// catmail_pixel.h — 纯 C++ RGB565 帧缓冲与像素绘图（无 Arduino / 无 M5 依赖）
// 网页端可直接复用：把 framebuffer() 的 uint16_t[] 上传到 Canvas(ImageData) 即可。
#ifndef CATMAIL_PIXEL_H
#define CATMAIL_PIXEL_H

#include <cstdint>
#include <cstddef>
#include <cstdio>
#include "catmail_game.h"

namespace catmail {

static const int SCR_W = VIEW_W;   // 240
static const int SCR_H = VIEW_H;   // 135

// ---- RGB565 ----
inline uint16_t rgb565(int r, int g, int b) {
  if (r < 0) r = 0; if (r > 255) r = 255;
  if (g < 0) g = 0; if (g > 255) g = 255;
  if (b < 0) b = 0; if (b > 255) b = 255;
  return (uint16_t)(((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3));
}

// 调色板（RGB565 常量）
namespace col {
  static const uint16_t SKY_TOP    = rgb565( 96,176,238);
  static const uint16_t SKY_BOT    = rgb565(176,224,248);
  static const uint16_t CLOUD      = rgb565(255,255,255);
  static const uint16_t CLOUD_SH   = rgb565(222,234,246);
  static const uint16_t FAR_A      = rgb565(150,178,206);
  static const uint16_t FAR_B      = rgb565(132,160,190);
  static const uint16_t ROOF_RED   = rgb565(214, 84, 74);
  static const uint16_t ROOF_BLUE  = rgb565( 74,124,196);
  static const uint16_t ROOF_YEL   = rgb565(236,180, 66);
  static const uint16_t ROOF_GRN   = rgb565( 92,170,110);
  static const uint16_t WALL       = rgb565(246,236,214);
  static const uint16_t WALL_ALT   = rgb565(232,214,190);
  static const uint16_t WIN_LIT    = rgb565(255,224,120);
  static const uint16_t WIN_DARK   = rgb565( 90,110,140);
  static const uint16_t ROOF_TILE  = rgb565( 40, 40, 56);
  static const uint16_t CAT_BODY   = rgb565(240,150, 50);
  static const uint16_t CAT_DARK   = rgb565(206,116, 30);
  static const uint16_t CAT_BELLY  = rgb565(255,228,180);
  static const uint16_t CAT_EARIN  = rgb565(240,150,170);
  static const uint16_t CAT_LINE   = rgb565( 60, 34, 12);
  static const uint16_t FISH       = rgb565(255,224, 60);   // 亮黄（原天蓝，与背景太接近）
  static const uint16_t FISH_DK    = rgb565(235,120, 20);   // 深橙（尾鳍/轮廓）
  static const uint16_t POST_RED   = rgb565(222, 50, 50);
  static const uint16_t POST_DK    = rgb565(150, 26, 26);
  static const uint16_t WHITE      = rgb565(255,255,255);
  static const uint16_t BLACK      = rgb565(  0,  0,  0);
  static const uint16_t INK        = rgb565( 30, 30, 46);
  static const uint16_t HINT       = rgb565(255,238, 90);
  static const uint16_t HINT_DK    = rgb565(210,120, 20);
  static const uint16_t SHADE      = rgb565( 20, 20, 30);
}

// 屋顶配色 / 提亮：drawTerrain 在定义之前使用它们，这里先声明
inline uint16_t ROOF_COLORS(int s);
inline uint16_t lighten(uint16_t c);

// ---- 帧缓冲 ----
class FrameBuffer {
public:
  uint16_t buf[SCR_W * SCR_H];

  inline void clear(uint16_t c) {
    for (int i = 0; i < SCR_W * SCR_H; ++i) buf[i] = c;
  }
  inline void setPixel(int x, int y, uint16_t c) {
    if (x < 0 || y < 0 || x >= SCR_W || y >= SCR_H) return;
    buf[y * SCR_W + x] = c;
  }
  inline uint16_t getPixel(int x, int y) const {
    if (x < 0 || y < 0 || x >= SCR_W || y >= SCR_H) return 0;
    return buf[y * SCR_W + x];
  }
  inline void fillRect(int x, int y, int w, int h, uint16_t c) {
    if (x < 0) { w += x; x = 0; }
    if (y < 0) { h += y; y = 0; }
    if (x + w > SCR_W) w = SCR_W - x;
    if (y + h > SCR_H) h = SCR_H - y;
    if (w <= 0 || h <= 0) return;
    for (int yy = y; yy < y + h; ++yy) {
      uint16_t* row = buf + yy * SCR_W + x;
      for (int xx = 0; xx < w; ++xx) row[xx] = c;
    }
  }
  inline void frameBuf(void) {}
  inline const uint16_t* data() const { return buf; }
};

// 竖直渐变天空
inline void drawSky(FrameBuffer& fb) {
  for (int y = 0; y < GROUND_TOP + 8; ++y) {
    int t = (y << 8) / (GROUND_TOP + 8);
    int r = 96  + ((176 - 96)  * t >> 8);
    int g = 176 + ((224 - 176) * t >> 8);
    int b = 238 + ((248 - 238) * t >> 8);
    uint16_t c = rgb565(r, g, b);
    for (int x = 0; x < SCR_W; ++x) fb.buf[y * SCR_W + x] = c;
  }
}

// 云（视差慢速）
inline void drawClouds(FrameBuffer& fb, int32_t camX) {
  static const int cw[5] = {26, 34, 22, 30, 24};
  static const int cx0[5]= {10, 70, 130, 190, 250};
  static const int cy[5] = {14, 26, 10, 30, 20};
  int period = 300;
  for (int i = 0; i < 5; ++i) {
    int base = cx0[i] - (camX / 3) % period;
    while (base < -cw[i]) base += period;
    while (base > SCR_W) base -= period;
    int x = base, y = cy[i], w = cw[i];
    // 三团椭圆近似（矩形+圆角）
    fb.fillRect(x + w/4, y, w/2, 6, col::CLOUD);
    fb.fillRect(x, y + 3, w, 6, col::CLOUD);
    fb.fillRect(x + 2, y + 8, w - 4, 3, col::CLOUD_SH);
  }
}

// 远景楼群剪影（视差中速）
inline void drawFarBuildings(FrameBuffer& fb, int32_t camX) {
  int bw = 22;
  int off = (camX / 2) % (bw * 6);
  static const int hs[6] = {20, 30, 16, 26, 22, 34};
  for (int k = -1; k < SCR_W / bw + 2; ++k) {
    int idx = ((k % 6) + 6) % 6;
    int x = k * bw - off;
    int h = hs[idx];
    int y = SKYLINE_FAR - h + 20;
    uint16_t c = (idx & 1) ? col::FAR_A : col::FAR_B;
    fb.fillRect(x, y, bw - 2, GROUND_TOP + 8 - y, c);
  }
}

// 主地形：彩色屋顶平台 + 缺口
inline void drawTerrain(FrameBuffer& fb, const Game& g) {
  int camX = g.camX;
  int startSeg = (int)(camX / SEG_PERIOD) - 1;
  int endSeg   = (int)((camX + SCR_W) / SEG_PERIOD) + 1;
  for (int s = startSeg; s <= endSeg && s < LEVEL_SEGS; ++s) {
    if (s < 0) continue;
    int wx = s * SEG_PERIOD;
    int x  = wx - camX;
    // 画面与判定共用同一张缺口表：坑从下一段起点 (s+1)*SEG_PERIOD 开始
    int solid = SEG_PERIOD;
    if (overGap(g, wx + 1)) {
      x += GAP_LEN;
      solid = SEG_LEN;
    }
    uint16_t roof = ROOF_COLORS(s);
    // 屋顶瓦面（厚 8px）
    fb.fillRect(x, GROUND_TOP, solid, 8, roof);
    // 瓦片高光
    for (int tx = 0; tx < solid; tx += 8)
      fb.fillRect(x + tx, GROUND_TOP, 8, 2, lighten(roof));
    // 墙体向下延伸
    int wallTop = GROUND_TOP + 8;
    uint16_t wall = (s & 1) ? col::WALL : col::WALL_ALT;
    fb.fillRect(x + 4, wallTop, solid - 8, SCR_H - wallTop, wall);
    // 窗户
    for (int wxp = 12; wxp < solid - 12; wxp += 26) {
      bool lit = (((s * 7 + wxp) & 3) != 0);
      fb.fillRect(x + wxp, wallTop + 6, 10, 10, lit ? col::WIN_LIT : col::WIN_DARK);
      fb.fillRect(x + wxp + 4, wallTop + 6, 2, 10, col::ROOF_TILE);
    }
    // 烟囱
    int chx = x + 20 + (s % 3) * 24;
    fb.fillRect(chx, GROUND_TOP - 12, 8, 12, col::ROOF_TILE);
    fb.fillRect(chx - 1, GROUND_TOP - 13, 10, 2, col::INK);
  }
}

uint16_t ROOF_COLORS(int s) {
  static const uint16_t pal[4] = {col::ROOF_RED, col::ROOF_BLUE, col::ROOF_YEL, col::ROOF_GRN};
  return pal[((s % 4) + 4) % 4];
}
uint16_t lighten(uint16_t c) {
  int r = (c >> 11) & 0x1F; int g = (c >> 5) & 0x3F; int b = c & 0x1F;
  r = r + (31 - r) / 3; g = g + (63 - g) / 3; b = b + (31 - b) / 3;
  return (uint16_t)((r << 11) | (g << 5) | b);
}

// 橘猫跑步精灵（screen x 固定，脚底 catY）
inline void drawCat(FrameBuffer& fb, int x, int footY, int animTick, bool onGround) {
  int phase = (animTick / 6) % 4;
  uint16_t body = col::CAT_BODY, dark = col::CAT_DARK, belly = col::CAT_BELLY, line = col::CAT_LINE;
  int by = footY - 22;         // 身体顶
  // 身体
  fb.fillRect(x + 2, by + 6, 22, 12, body);
  fb.fillRect(x + 4, by + 16, 18, 3, belly);
  // 头
  fb.fillRect(x + 18, by, 12, 12, body);
  // 耳朵
  fb.fillRect(x + 19, by - 4, 3, 4, body);
  fb.fillRect(x + 27, by - 4, 3, 4, body);
  fb.fillRect(x + 20, by - 3, 1, 2, col::CAT_EARIN);
  fb.fillRect(x + 28, by - 3, 1, 2, col::CAT_EARIN);
  // 眼 + 鼻
  fb.setPixel(x + 23, by + 4, line);
  fb.setPixel(x + 27, by + 4, line);
  fb.setPixel(x + 25, by + 7, col::CAT_EARIN);
  // 条纹
  fb.fillRect(x + 6, by + 7, 2, 6, dark);
  fb.fillRect(x + 11, by + 7, 2, 6, dark);
  // 尾巴（摆动）
  int tw = (phase == 0 || phase == 2) ? 0 : 2;
  fb.fillRect(x - 2, by + 4 - tw, 5, 3, body);
  fb.fillRect(x - 3, by + 1 - tw, 3, 4, dark);
  // 腿（四相位跑动）
  int l1 = 0, l2 = 0, l3 = 0, l4 = 0;
  if (!onGround) { l1 = l2 = l3 = l4 = 2; } // 空中收腿
  else {
    static const int A[4][4] = {{0,4,4,0},{2,2,2,2},{4,0,0,4},{2,2,2,2}};
    l1=A[phase][0]; l2=A[phase][1]; l3=A[phase][2]; l4=A[phase][3];
  }
  fb.fillRect(x + 4,  footY - 6 + l1, 3, 6 - l1, body);
  fb.fillRect(x + 8,  footY - 6 + l2, 3, 6 - l2, dark);
  fb.fillRect(x + 15, footY - 6 + l3, 3, 6 - l3, dark);
  fb.fillRect(x + 19, footY - 6 + l4, 3, 6 - l4, body);
}

// 小鱼
inline void drawFish(FrameBuffer& fb, int x, int y, bool taken) {
  if (taken) return;
  uint16_t c = col::FISH, d = col::FISH_DK;
  // 深色外轮廓（先画大一圈，再叠亮黄身体）
  fb.fillRect(x - 5, y - 3, 10, 7, d);
  fb.fillRect(x + 3, y - 5, 6, 5, d);
  fb.fillRect(x + 3, y + 0, 6, 5, d);
  fb.fillRect(x - 4, y - 2, 8, 5, c);
  fb.fillRect(x + 4, y - 4, 4, 3, d);   // 尾
  fb.fillRect(x + 4, y + 1, 4, 3, d);
  fb.setPixel(x - 2, y - 1, col::BLACK);
}

// 红色邮筒
inline void drawPostBox(FrameBuffer& fb, int32_t worldX, int32_t camX) {
  int x = worldX - camX;
  if (x < -24 || x > SCR_W) return;
  int top = GROUND_TOP - 34;
  fb.fillRect(x, top, 20, 34, col::POST_RED);
  fb.fillRect(x, top, 20, 4, col::POST_DK);
  fb.fillRect(x - 2, top - 3, 24, 4, col::POST_DK);
  fb.fillRect(x + 3, top + 10, 14, 8, col::WHITE);     // 投信口牌
  fb.fillRect(x + 5, top + 12, 10, 4, col::INK);
  fb.fillRect(x - 2, GROUND_TOP - 2, 24, 4, col::POST_DK);
}

// 起跳提示（醒目箭头 + JUMP!）
inline void drawJumpHint(FrameBuffer& fb, int x, int footY) {
  int bx = x + 6, by = footY - 40;
  // 闪烁底色
  fb.fillRect(bx, by, 16, 16, col::HINT);
  fb.fillRect(bx + 1, by + 1, 14, 14, col::HINT_DK);
  // 向上箭头
  fb.fillRect(bx + 6, by + 3, 4, 8, col::WHITE);
  fb.fillRect(bx + 3, by + 6, 10, 2, col::WHITE);
  fb.fillRect(bx + 5, by + 4, 6, 2, col::WHITE);
  fb.fillRect(bx + 4, by + 12, 8, 2, col::WHITE);
}

// ---- 极小 5x7 点阵字体（A-Z 0-9 空格 ! ? . :）----
struct Glyph { char ch; uint8_t rows[7]; };
// 每行 bit4..bit0 = 左..右
inline const Glyph* fontData(int& n) {
  static const Glyph F[] = {
    {' ',{0,0,0,0,0,0,0}},
    {'!',{0x04,0x04,0x04,0x04,0x04,0x00,0x04}},
    {'?',{0x1E,0x01,0x02,0x04,0x04,0x00,0x04}},
    {'.',{0,0,0,0,0,0,0x04}},
    {':',{0,0x04,0,0,0,0x04,0}},
    {'-',{0,0,0,0x1F,0,0,0}},
    {'/',{0x01,0x02,0x02,0x04,0x08,0x08,0x10}},
    {'A',{0x0E,0x11,0x11,0x1F,0x11,0x11,0x11}},
    {'B',{0x1E,0x11,0x11,0x1E,0x11,0x11,0x1E}},
    {'C',{0x0E,0x11,0x10,0x10,0x10,0x11,0x0E}},
    {'D',{0x1E,0x11,0x11,0x11,0x11,0x11,0x1E}},
    {'E',{0x1F,0x10,0x10,0x1E,0x10,0x10,0x1F}},
    {'F',{0x1F,0x10,0x10,0x1E,0x10,0x10,0x10}},
    {'G',{0x0E,0x11,0x10,0x17,0x11,0x11,0x0F}},
    {'H',{0x11,0x11,0x11,0x1F,0x11,0x11,0x11}},
    {'I',{0x0E,0x04,0x04,0x04,0x04,0x04,0x0E}},
    {'J',{0x07,0x02,0x02,0x02,0x02,0x12,0x0C}},
    {'K',{0x11,0x12,0x14,0x18,0x14,0x12,0x11}},
    {'L',{0x10,0x10,0x10,0x10,0x10,0x10,0x1F}},
    {'M',{0x11,0x1B,0x15,0x15,0x11,0x11,0x11}},
    {'N',{0x11,0x19,0x15,0x13,0x11,0x11,0x11}},
    {'O',{0x0E,0x11,0x11,0x11,0x11,0x11,0x0E}},
    {'P',{0x1E,0x11,0x11,0x1E,0x10,0x10,0x10}},
    {'Q',{0x0E,0x11,0x11,0x11,0x15,0x12,0x0D}},
    {'R',{0x1E,0x11,0x11,0x1E,0x14,0x12,0x11}},
    {'S',{0x0F,0x10,0x10,0x0E,0x01,0x01,0x1E}},
    {'T',{0x1F,0x04,0x04,0x04,0x04,0x04,0x04}},
    {'U',{0x11,0x11,0x11,0x11,0x11,0x11,0x0E}},
    {'V',{0x11,0x11,0x11,0x11,0x11,0x0A,0x04}},
    {'W',{0x11,0x11,0x11,0x15,0x15,0x1B,0x11}},
    {'X',{0x11,0x11,0x0A,0x04,0x0A,0x11,0x11}},
    {'Y',{0x11,0x11,0x0A,0x04,0x04,0x04,0x04}},
    {'Z',{0x1F,0x01,0x02,0x04,0x08,0x10,0x1F}},
    {'0',{0x0E,0x11,0x13,0x15,0x19,0x11,0x0E}},
    {'1',{0x04,0x0C,0x04,0x04,0x04,0x04,0x0E}},
    {'2',{0x0E,0x11,0x01,0x02,0x04,0x08,0x1F}},
    {'3',{0x1F,0x02,0x04,0x02,0x01,0x11,0x0E}},
    {'4',{0x02,0x06,0x0A,0x12,0x1F,0x02,0x02}},
    {'5',{0x1F,0x10,0x1E,0x01,0x01,0x11,0x0E}},
    {'6',{0x06,0x08,0x10,0x1E,0x11,0x11,0x0E}},
    {'7',{0x1F,0x01,0x02,0x04,0x08,0x08,0x08}},
    {'8',{0x0E,0x11,0x11,0x0E,0x11,0x11,0x0E}},
    {'9',{0x0E,0x11,0x11,0x0F,0x01,0x02,0x0C}},
  };
  n = (int)(sizeof(F) / sizeof(F[0]));
  return F;
}

inline const Glyph* findGlyph(char ch) {
  int n; const Glyph* f = fontData(n);
  if (ch >= 'a' && ch <= 'z') ch = char(ch - 'a' + 'A');
  for (int i = 0; i < n; ++i) if (f[i].ch == ch) return &f[i];
  return &f[0];
}

inline void drawText(FrameBuffer& fb, int x, int y, const char* s,
                     uint16_t fg, uint16_t bg, bool opaque, int scale = 1) {
  int cx = x;
  for (const char* p = s; *p; ++p) {
    const Glyph* gl = findGlyph(*p);
    for (int r = 0; r < 7; ++r) {
      uint8_t bits = gl->rows[r];
      for (int cbit = 0; cbit < 5; ++cbit) {
        bool on = bits & (1 << (4 - cbit));
        for (int sy = 0; sy < scale; ++sy)
          for (int sx = 0; sx < scale; ++sx) {
            if (on) fb.setPixel(cx + cbit*scale + sx, y + r*scale + sy, fg);
            else if (opaque) fb.setPixel(cx + cbit*scale + sx, y + r*scale + sy, bg);
          }
      }
    }
    cx += 6 * scale;
  }
}

// HUD
inline void drawHud(FrameBuffer& fb, const Game& g) {
  drawText(fb, 4, 4, "FISH", col::WHITE, col::SHADE, true, 1);
  char num[8]; int nn = 0;
  int v = g.fishCount; if (v == 0) num[nn++]='0'; else { char tmp[8]; int t=0; while(v>0){tmp[t++]=char('0'+v%10);v/=10;} while(t>0)num[nn++]=tmp[--t]; }
  num[nn]=0;
  drawText(fb, 34, 4, num, col::HINT, col::SHADE, true, 1);
  // 进度条
  int prog = (int)((long long)(g.camX + CAT_X) * 100 / POST_X); if (prog>100) prog=100; if(prog<0)prog=0;
  fb.fillRect(120, 5, 82, 6, col::SHADE);
  fb.fillRect(120, 5, (82 * prog) / 100, 6, col::ROOF_GRN);
}

// 渲染整帧
inline void render(FrameBuffer& fb, const Game& g) {
  drawSky(fb);
  drawClouds(fb, g.camX);
  drawFarBuildings(fb, g.camX);
  drawTerrain(fb, g);

  // 邮筒
  drawPostBox(fb, POST_X, g.camX);

  // 小鱼
  for (int i = 0; i < g.fishTotal; ++i) {
    if (g.fish[i].taken) continue;
    int sx = g.fish[i].x - g.camX;
    if (sx < -8 || sx > SCR_W + 8) continue;
    drawFish(fb, sx, g.fish[i].y, false);
  }

  // 猫
  drawCat(fb, CAT_X - 14, g.catY, g.animTick, g.onGround);  // 身体中心对准脚底
  if (g.hintTimer > 0 && g.onGround)
    drawJumpHint(fb, CAT_X - 14, g.catY);

  drawHud(fb, g.state == ST_TITLE ? g : g);

  // 覆盖层文案
  if (g.state == ST_TITLE) {
    fb.fillRect(30, 25, 180, 46, col::SHADE);
    drawText(fb, 66, 31, "CAT MAIL", col::HINT, col::SHADE, true, 2);
    drawText(fb, 44, 51, "PRESS A TO START", col::WHITE, col::SHADE, true, 1);
  } else if (g.state == ST_PAUSE) {
    fb.fillRect(70, 52, 100, 26, col::SHADE);
    drawText(fb, 88, 60, "PAUSED", col::HINT, col::SHADE, true, 2);
  } else if (g.state == ST_DEAD) {
    fb.fillRect(48, 44, 144, 44, col::SHADE);
    drawText(fb, 66, 50, "MISSING!", col::ROOF_RED, col::SHADE, true, 2);
    drawText(fb, 58, 70, "PRESS A RETRY", col::WHITE, col::SHADE, true, 1);
  } else if (g.state == ST_WIN) {
    fb.fillRect(36, 40, 168, 48, col::SHADE);
    drawText(fb, 54, 46, "DELIVERED", col::ROOF_GRN, col::SHADE, true, 2);
    char sc[12]; snprintf(sc, sizeof(sc), "SCORE %d", g.score);
    drawText(fb, 52, 70, sc, col::WHITE, col::SHADE, true, 1);
    drawText(fb, 150, 70, "A:NEW", col::HINT, col::SHADE, true, 1);
  }
}

} // namespace catmail

#endif // CATMAIL_PIXEL_H
