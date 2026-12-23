// catmail_game.h — 《橘猫快递》纯 C++ 游戏逻辑（无 Arduino / 无 M5 依赖）
// 可被嵌入式固件与网页(WebAssembly/JS)共用。仅使用整型定点运算。
#ifndef CATMAIL_GAME_H
#define CATMAIL_GAME_H

#include <cstdint>
#include <cstddef>

namespace catmail {

// ---- 世界常量（单位：像素）----
static const int VIEW_W        = 240;   // 横屏可视宽度
static const int VIEW_H        = 135;   // 横屏可视高度
static const int GROUND_TOP    = 96;    // 屋顶行走面 y（脚底所在）
static const int SKYLINE_FAR   = 34;    // 远景楼群顶部基准
static const int SKYLINE_NEAR  = 52;    // 中景楼群顶部基准
static const int SEG_LEN       = 96;    // 每段屋顶长度
static const int GAP_LEN       = 30;    // 缺口宽度（必须小于 JUMP_DIST）
static const int SEG_PERIOD    = SEG_LEN + GAP_LEN;   // 126
static const int LEVEL_SEGS    = 18;    // 关卡段数
static const int WORLD_END     = SEG_LEN * LEVEL_SEGS;
static const int POST_X        = (LEVEL_SEGS - 1) * SEG_PERIOD + 58;  // 红色邮筒 x（最后一段屋顶上）
static const int CAT_X         = 46;    // 小猫脚中心固定屏幕 x（世界坐标 = camX + CAT_X）

// ---- 运动/跳跃参数（用户指定 Q8 值）----
static const int RUN_SPEED     = 2;     // 自动跑速度 px/frame
static const int GRAVITY_Q8    = 52;    // ≈0.203 px/frame²  (52/256)
static const int JUMP_VQ8      = -960;  // ≈-3.75 px/frame   (-960/256)
// 由上面三量推出（全部整型，无浮点）：
static const int AIR_FRAMES    = (-JUMP_VQ8 * 2) / GRAVITY_Q8;                       // 36 帧滞空
static const int JUMP_DIST     = AIR_FRAMES * RUN_SPEED;                             // 72 px > GAP_LEN
static const int JUMP_APEX     = (((-JUMP_VQ8) * (-JUMP_VQ8)) >> 8) / (2 * GRAVITY_Q8);  // 峰值高度 ≈34 px

static const int FALL_LIMIT_Y  = VIEW_H + 24;  // 脚底低于此值即判定失败（屋顶以下不再返回）
static const int HINT_LEAD     = 36;    // 起跳提示提前量（像素）：提示亮起到坑沿 36px≈18 帧窗口
static const int HINT_WINDOW   = 20;    // 提示保持可见的帧数
static const int MAX_FISH      = 12;
static const int MAX_GAPS      = LEVEL_SEGS;

enum State : uint8_t {
  ST_TITLE = 0,   // 待开始
  ST_PLAY  = 1,   // 游戏中
  ST_PAUSE = 2,   // 暂停
  ST_DEAD  = 3,   // 掉进缺口
  ST_WIN   = 4    // 送信成功
};

struct Fish {
  int32_t x;
  int32_t y;
  bool taken;
};

struct Game {
  uint8_t  state;
  int32_t  camX;          // 摄像机左边界（世界坐标）
  int32_t  catY;          // 脚底屏幕 y（渲染用，整数像素）
  int32_t  yQ8;           // 离地高度 <<8（0 = 站在屋顶面上，正值向上）
  int32_t  vyQ8;          // 垂直速度 <<8（向上为负增量，见 update）
  bool     onGround;
  int32_t  frame;         // 逻辑帧计数（含暂停时不累加）
  int32_t  animTick;      // 跑步动画相位
  int32_t  fishCount;
  int32_t  score;
  int32_t  deaths;
  int32_t  bestFish;
  Fish     fish[MAX_FISH];
  int32_t  gapStart[MAX_GAPS];
  int32_t  gapEnd[MAX_GAPS];
  int32_t  gapNum;
  int32_t  hintTimer;     // 起跳提示倒计时（帧）
  int32_t  flashTimer;    // 过关闪光
  int32_t  fishTotal;     // 本关小鱼总数
};

// 第 s 段之后的缺口：实心屋顶一直铺到 SEG_PERIOD（未设坑时整段连续，不会出现假坑）
inline int segGapStart(int s) { return (s + 1) * SEG_PERIOD; }
inline int segGapEnd(int s)   { return (s + 1) * SEG_PERIOD + GAP_LEN; }

// 每次开始/重试都从零计：分数、鱼数、帧数全部归零
inline void resetRun(Game& g) {
  g.camX = 0;
  g.catY = GROUND_TOP;
  g.yQ8 = 0;
  g.vyQ8 = 0;
  g.onGround = true;
  g.animTick = 0;
  g.frame = 0;
  g.score = 0;
  g.fishCount = 0;
  g.hintTimer = 0;
  g.flashTimer = 0;
  for (int i = 0; i < MAX_FISH; ++i) { g.fish[i].taken = false; }
}

// 关卡：坑只建在 gapSeg[] 指定的段落（画面与判定共用同一张表），
// 相邻坑之间至少留 2 段屋顶；首段与邮筒所在末段永不设坑。
inline void buildLevel(Game& g) {
  static const int gapSeg[5] = {3, 6, 9, 12, 15};
  g.gapNum = 0;
  for (int i = 0; i < (int)(sizeof(gapSeg) / sizeof(gapSeg[0])); ++i) {
    int s = gapSeg[i];
    if (s <= 0 || s >= LEVEL_SEGS - 1) continue;
    g.gapStart[g.gapNum] = segGapStart(s);
    g.gapEnd[g.gapNum]   = segGapEnd(s);
    ++g.gapNum;
  }

  int f = 0;
  // 屋顶上的小鱼（全部落在实心屋顶，站在地面即可吃到）
  for (int s = 0; s < LEVEL_SEGS && f < MAX_FISH; ++s) {
    bool isGapSeg = false;
    for (int i = 0; i < g.gapNum; ++i)
      if (g.gapStart[i] == segGapStart(s)) isGapSeg = true;
    if (isGapSeg) continue;                 // 坑所在段不放地面鱼
    if ((s % 2) != 1) continue;
    if (s == LEVEL_SEGS - 1) continue;      // 邮筒段留给终点
    g.fish[f].x = s * SEG_PERIOD + 44;
    g.fish[f].y = GROUND_TOP - 12;          // 猫身中心高度，无需跳跃
    g.fish[f].taken = false; ++f;
  }
  // 坑上空的小鱼：正对缺口中心，y=57（起跳后约 18 帧到达该处，正好是弧顶）
  for (int i = 0; i < g.gapNum && f < MAX_FISH; ++i) {
    g.fish[f].x = (g.gapStart[i] + g.gapEnd[i]) / 2;
    g.fish[f].y = 57;
    g.fish[f].taken = false; ++f;
  }
  g.fishTotal = f;
}

inline void initGame(Game& g) {
  g.state = ST_TITLE;
  g.frame = 0;
  g.score = 0;
  g.deaths = 0;
  g.bestFish = 0;
  buildLevel(g);
  resetRun(g);
}

// 只有"真实缺口表"里的区间才算空：画面与判定共用 gapStart/gapEnd
inline bool overGap(const Game& g, int32_t x) {
  for (int i = 0; i < g.gapNum; ++i) {
    if (x > g.gapStart[i] && x < g.gapEnd[i]) return true;
  }
  return false;
}

// 起跳窗口：[gapStart-HINT_LEAD, gapStart+HINT_LATE]。
// 滞空 AIR_FRAMES=36 帧 × RUN_SPEED=2 = 72px ≥ GAP_LEN(30) + HINT_LEAD(36)，
// 因此窗口内任意一帧起跳（含提示亮起后约 10 帧才按）都能落到坑的另一侧。
static const int HINT_LATE = 4;
inline bool inJumpWindow(const Game& g, int32_t foot) {
  for (int i = 0; i < g.gapNum; ++i) {
    if (foot >= g.gapStart[i] - HINT_LEAD && foot <= g.gapStart[i] + HINT_LATE) return true;
  }
  return false;
}

// A 键按下：开始 / 跳跃 / 重试
inline void pressA(Game& g) {
  switch (g.state) {
    case ST_TITLE: g.state = ST_PLAY; resetRun(g); break;
    case ST_PLAY:
      if (g.onGround) {
        g.vyQ8 = JUMP_VQ8;
        g.onGround = false;
        g.hintTimer = 0;
      }
      break;
    case ST_DEAD:  g.state = ST_PLAY; resetRun(g); break;
    case ST_WIN:   g.state = ST_PLAY; resetRun(g); break;
    default: break;
  }
}

// B 键按下：暂停 / 继续
inline void pressB(Game& g) {
  if (g.state == ST_PLAY) g.state = ST_PAUSE;
  else if (g.state == ST_PAUSE) g.state = ST_PLAY;
}

// 每帧调用一次（约 60Hz）
inline void update(Game& g) {
  if (g.state != ST_PLAY) return;
  ++g.frame;

  // 自动前进
  g.camX += RUN_SPEED;
  ++g.animTick;

  int32_t foot = g.camX + CAT_X;

  // ---- 垂直物理（yQ8 = 相对屋顶的高度<<8，正=上方，负=坑内下方）----
  if (!g.onGround) {
    int32_t prevY = g.yQ8;
    g.vyQ8 += GRAVITY_Q8;               // 向上为负初速，逐帧被重力拉回
    g.yQ8  -= g.vyQ8;                   // 高度积分
    // 仅在“从非负穿越到非正”的那一帧做一次落地判定
    if (prevY >= 0 && g.yQ8 <= 0) {
      if (!overGap(g, foot)) {          // 脚下是实心屋顶 → 站稳
        g.yQ8 = 0; g.vyQ8 = 0; g.onGround = true;
      }
      // 否则继续以负高度下沉，本帧及以后都不再复位（不会自动爬回屋顶）
    }
    g.catY = GROUND_TOP + ((-g.yQ8 + 255) >> 8);   // 向下取整，保证坑内单调下坠
    if (g.yQ8 > 0) g.catY = GROUND_TOP - (g.yQ8 >> 8);
    if (g.catY > FALL_LIMIT_Y) {        // 掉出画面底部 → 失败
      ++g.deaths;
      if (g.fishCount > g.bestFish) g.bestFish = g.fishCount;
      g.state = ST_DEAD;
      g.onGround = true;
      g.yQ8 = 0; g.vyQ8 = 0; g.catY = GROUND_TOP;
      return;
    }
  } else {
    g.catY = GROUND_TOP;
    g.yQ8 = 0;
    // 跑到真实缺口上 → 失去支撑开始坠落
    if (overGap(g, foot)) {
      g.onGround = false;
      g.vyQ8 = 0;
      g.yQ8 = 0;
    }
  }

  // ---- 起跳提示：进入窗口即点亮并保持 HINT_WINDOW 帧可见 ----
  if (g.onGround && inJumpWindow(g, foot)) {
    g.hintTimer = HINT_WINDOW;
  } else if (g.hintTimer > 0) {
    --g.hintTimer;
  }

  // 收集小鱼
  for (int i = 0; i < MAX_FISH; ++i) {
    if (g.fish[i].taken) continue;
    int dx = g.fish[i].x - foot;
    int dy = g.fish[i].y - (g.catY - 8);
    if (dx > -9 && dx < 9 && dy > -11 && dy < 11) {
      g.fish[i].taken = true;
      ++g.fishCount;
      g.score += 10;
    }
  }

  // 到达邮筒 → 过关
  if (g.camX + CAT_X >= POST_X) {
    g.state = ST_WIN;
    g.score += 100;
    if (g.fishCount > g.bestFish) g.bestFish = g.fishCount;
    g.flashTimer = 30;
  }
}

inline const char* stateName(uint8_t s) {
  switch (s) {
    case ST_TITLE: return "TITLE";
    case ST_PLAY:  return "PLAY";
    case ST_PAUSE: return "PAUSE";
    case ST_DEAD:  return "DEAD";
    case ST_WIN:   return "WIN";
    default:       return "?";
  }
}

} // namespace catmail

#endif // CATMAIL_GAME_H
