#include <string.h>
#include "globals.h"
#include "system_control.h"
#include "points.h"
#include "game_logic.h"
#include "display.h"
#include "colors.h"
#include "stepper.h"
#include "settings.h"

static const char* getModeDisplayName(GameMode mode) {
  switch (mode) {
    case GameMode::B_SHOOTING:     return "B-SHOOTING";
    case GameMode::CLASSIC:        return "CLASSIC";
    case GameMode::FLASH_BAN:      return "FLASH BAN";
    case GameMode::FLASH_BAN_EX:   return "FLASH EX";
    case GameMode::FLASH_BAN_B:    return "FLASH-B";
    case GameMode::FLASH_BAN_EX_B: return "FLASH EX-B";
    case GameMode::SPEED_KING:     return "SPEED KING";
    case GameMode::SETTINGS:       return "SETTINGS";
    case GameMode::SPEED_KING_X3:  return "SPEED X3";
    default: return "";
  }
}

static const char* getModeSerialName(GameMode mode) {
  switch (mode) {
    case GameMode::B_SHOOTING:     return "B-Shooting";
    case GameMode::CLASSIC:        return "Classic";
    case GameMode::FLASH_BAN:      return "Flash Ban";
    case GameMode::FLASH_BAN_EX:   return "Flash EX";
    case GameMode::FLASH_BAN_B:    return "Flash-B";
    case GameMode::FLASH_BAN_EX_B: return "Flash EX-B";
    case GameMode::SPEED_KING:     return "SpeedKing";
    case GameMode::SETTINGS:       return "Settings";
    case GameMode::SPEED_KING_X3:  return "SpeedKing X";
    default: return "";
  }
}

static uint16_t getModeTextColor(GameMode mode) {
  switch (mode) {
    case GameMode::FLASH_BAN_B:
    case GameMode::FLASH_BAN_EX_B:
      return myBLUE;
    default:
      return myWHITE;
  }
}

// モード名表示エリア(0,20,64,12)を塗り直してテキストを1フレーム分描画
static void drawModeNameFrame(int16_t x, uint16_t color, const char* name) {
  dma_display->fillRect(0, 20, 64, 11, dma_display->color444(0, 0, 3)); // モード名バー背景(かなり薄い青)
  dma_display->setTextSize(1);
  dma_display->setTextColor(color);
  dma_display->setCursor(x, 22);
  dma_display->print(name);
}

// モード名を画面外から中央揃え位置までスライドインさせる。
// dir>=0: 右外(x=64)から左へ / dir<0: 左外(文字列幅ぶん外)から右へ(エンコーダー左回転時)
// ダブルバッファ構成のため、1フレーム描画するごとにflipDMABufferで表示に反映する
static void slideInModeName(const char* name, uint16_t color, int dir) {
  const int16_t charWidthPx = 6; // GFXデフォルトフォント(textSize 1)の1文字あたりの幅
  const int16_t nameWidthPx = (int16_t)strlen(name) * charWidthPx;
  const int16_t targetX     = (64 - nameWidthPx) / 2;
  const int16_t stepPx      = 4;
  const uint16_t stepDelayMs = 20;

  if (dir >= 0) {
    for (int16_t x = 64; x > targetX; x -= stepPx) {
      drawModeNameFrame(x, color, name);
      dma_display->flipDMABuffer();
      delay(stepDelayMs);
    }
  } else {
    for (int16_t x = -nameWidthPx; x < targetX; x += stepPx) {
      drawModeNameFrame(x, color, name);
      dma_display->flipDMABuffer();
      delay(stepDelayMs);
    }
  }
  drawModeNameFrame(targetX, color, name);
  dma_display->flipDMABuffer();
}

// 起動演出:タイトル枠(drawRect(1,0,62,19)相当)を左上から時計回りに
// 一周なぞって描くアニメーション。単一バッファ構成なので直接描画でよい
static void animateTitleFrame(uint16_t color) {
  const int16_t x0 = 1, y0 = 0, x1 = 62, y1 = 18; // 枠の四隅(両端含む)
  const uint8_t  pxPerStep   = 3;  // 1ステップで進むピクセル数
  const uint16_t stepDelayMs = 12; // 一周 約158px ≒ 0.6秒
  uint8_t n = 0;

  auto plot = [&](int16_t x, int16_t y) {
    dma_display->drawPixel(x, y, color);
    if (++n >= pxPerStep) { n = 0; delay(stepDelayMs); }
  };

  for (int16_t x = x0; x <= x1; x++)      plot(x, y0); // 上辺 →
  for (int16_t y = y0 + 1; y <= y1; y++)  plot(x1, y); // 右辺 ↓
  for (int16_t x = x1 - 1; x >= x0; x--)  plot(x, y1); // 下辺 ←
  for (int16_t y = y1 - 1; y > y0; y--)   plot(x0, y); // 左辺 ↑
}

// タイトル/枠/モード名背景バーの静的部分を描画
// animateFrame=true のとき枠を一周なぞって描き、完成後にタイトル文字を出す
static void drawSelectScreenStatic(bool animateFrame) {
  dma_display->clearScreen();
  dma_display->fillScreen(myBLACK);

  const uint16_t frameColor = myYELLOW;
  if (animateFrame) {
    animateTitleFrame(frameColor);
    delay(150); // 四角が完成してから文字を出すまでの間
  } else {
    dma_display->drawRect(1, 0, 62, 19, frameColor);
  }

  dma_display->setTextSize(1);
  dma_display->setTextColor(myRED);
  dma_display->setCursor(0, 2);
  dma_display->println(" B-BATTLE");
  dma_display->println("   STATION");

  dma_display->fillRect(0, 20, 64, 11, dma_display->color444(0, 0, 3)); // モード名バー背景(かなり薄い青)
}

void display_select_mode(bool animateFrame, int slideDir) {
  drawSelectScreenStatic(animateFrame);

  pixels.setPixelColor(0, LED_BLACK);
  pixels.setPixelColor(1, LED_BLACK);
  pixels.setPixelColor(2, LED_BLACK);
  pixels.show();
  delay(100);

  GameMode mode = getGameMode();
  Serial.println(getModeSerialName(mode));

  slideInModeName(getModeDisplayName(mode), getModeTextColor(mode), slideDir);
}

// キャリブレーション表示専用の3x5px極小フォント(スモールキャップ)。
// GFX標準フォントの最小(6x8)より目立たせたくないため自前定義。必要な文字のみ収録。
// 各グリフは5行×3bit(MSB=左)。
struct TinyGlyph { char c; uint8_t rows[5]; };
static const TinyGlyph TINY_FONT[] = {
  {'a', {0b010, 0b101, 0b111, 0b101, 0b101}},
  {'b', {0b110, 0b101, 0b110, 0b101, 0b110}},
  {'c', {0b011, 0b100, 0b100, 0b100, 0b011}},
  {'e', {0b111, 0b100, 0b110, 0b100, 0b111}},
  {'f', {0b111, 0b100, 0b110, 0b100, 0b100}},
  {'g', {0b011, 0b100, 0b101, 0b101, 0b011}},
  {'h', {0b101, 0b101, 0b111, 0b101, 0b101}},
  {'i', {0b111, 0b010, 0b010, 0b010, 0b111}},
  {'l', {0b100, 0b100, 0b100, 0b100, 0b111}},
  {'m', {0b101, 0b111, 0b111, 0b101, 0b101}},
  {'n', {0b110, 0b101, 0b101, 0b101, 0b101}},
  {'o', {0b010, 0b101, 0b101, 0b101, 0b010}},
  {'p', {0b110, 0b101, 0b110, 0b100, 0b100}},
  {'r', {0b110, 0b101, 0b110, 0b101, 0b101}},
  {'t', {0b111, 0b010, 0b010, 0b010, 0b010}},
  {'.', {0b000, 0b000, 0b000, 0b000, 0b010}},
  {'!', {0b010, 0b010, 0b010, 0b000, 0b010}},
};

// 3x5フォントで1文字4px送り。未収録文字は空白扱い。
static void printTinyText(int16_t x, int16_t y, const char* s, uint16_t color) {
  for (const char* p = s; *p; p++, x += 4) {
    for (const TinyGlyph& g : TINY_FONT) {
      if (g.c != *p) continue;
      for (uint8_t row = 0; row < 5; row++)
        for (uint8_t col = 0; col < 3; col++)
          if (g.rows[row] & (0b100 >> col)) dma_display->drawPixel(x + col, y + row, color);
      break;
    }
  }
}

// ホーミング(キャリブレーション)中の表示。完了後にdisplay_select_mode()を呼ぶこと。
// status: 進捗表示("right..." / "left..." / "complete!" など)。中央揃えで2行目に出す。
// ゲーム画面ではないので3x5極小フォント+暗めの色で控えめに表示する。
void display_calibrating(const char* status) {
  const uint16_t dimCyan = dma_display->color444(0, 9, 9);  // 通常表示(0,15,15)の3/5程度の輝度
  dma_display->fillScreen(myBLACK);
  printTinyText((PANEL_RES_X - (11 * 4 - 1)) / 2, 9, "calibrating", dimCyan);
  int16_t x = (PANEL_RES_X - ((int16_t)strlen(status) * 4 - 1)) / 2;
  if (x < 0) x = 0;
  printTinyText(x, 18, status, dimCyan);
}

// SETTINGS画面。6x8フォント4行(y=1/9/17/25)で32px高をフルに使う。
// 項目は5つで1画面に入り切らないため4項目/ページでページめくり(page=cursor/4)。
// 選択行は">"+シアン、非選択行はグレー、編集中の値は黄色で「回転で変更できる」状態を示す。
// 値は右端(x=63)に右揃え。RANDOM(6文字=36px)がx=27始まりでラベル(x=7〜25)と干渉しない。
void display_settings(uint8_t cursor, bool editing) {
  dma_display->fillScreen(myBLACK);
  dma_display->setTextSize(1);

  const uint16_t cyan = dma_display->color444(0, 15, 15);
  const uint16_t gray = dma_display->color444(6, 6, 6);

  const uint8_t NUM_ITEMS = 5;
  const uint8_t ROWS_PER_PAGE = 4;
  const char* labels[NUM_ITEMS] = {"MOT", "TH1", "TH2", "TH3", "TRY"};
  char values[NUM_ITEMS][8];
  snprintf(values[0], sizeof(values[0]), "%s",
           getMotionSetting() == STEPPER_MOTION_RANDOM ? "RANDOM" : "SLIDE");
  snprintf(values[1], sizeof(values[1]), "%d", (int)getSpeedTh1());
  snprintf(values[2], sizeof(values[2]), "%d", (int)getSpeedTh2());
  snprintf(values[3], sizeof(values[3]), "%d", (int)getSpeedTh3());
  snprintf(values[4], sizeof(values[4]), "%d", getSpeedKingTrials());

  const uint8_t page = cursor / ROWS_PER_PAGE;
  for (uint8_t row = 0; row < ROWS_PER_PAGE; row++) {
    const uint8_t item = page * ROWS_PER_PAGE + row;
    if (item >= NUM_ITEMS) break;
    const int16_t y = 1 + row * 8;
    const bool sel = (item == cursor);

    if (sel) {
      dma_display->setTextColor(cyan);
      dma_display->setCursor(0, y);
      dma_display->print('>');
    }

    dma_display->setTextColor(sel ? cyan : gray);
    dma_display->setCursor(7, y);
    dma_display->print(labels[item]);

    dma_display->setTextColor((sel && editing) ? myYELLOW : (sel ? cyan : gray));
    dma_display->setCursor(63 - 6 * (int16_t)strlen(values[item]), y);
    dma_display->print(values[item]);
  }
}

// 致命的エラー表示(ホーミング失敗など)。呼び出し側で停止する前提。
void display_fatal_error(const char* msg) {
  dma_display->fillScreen(myBLACK);
  dma_display->setTextSize(1);
  dma_display->setTextColor(myRED);
  dma_display->setCursor(17, 6);
  dma_display->print("ERROR");
  dma_display->setTextColor(myWHITE);
  dma_display->setCursor(2, 18);
  dma_display->print(msg);
}

// スタート演出中もモーターを動かすため、stepper_idle()を回しながら待つ。
// LCD_shooting_startviewはブロッキング演出のため、素のdelay()では
// stepper.run()が呼ばれず、モーションを開始しても実際にはモーターが動かない。
static void delayRunningStepper(unsigned long ms) {
  unsigned long t0 = millis();
  while (millis() - t0 < ms) {
    stepper_idle();
  }
}

void LCD_shooting_startview() {
  const uint8_t left   = 2;
  const uint8_t h      = 2;
  const uint8_t fillH  = 16;
  const uint8_t smallH = 10;
  const uint8_t largeH = 4;

  dma_display->fillScreen(myBLACK);
  dma_display->setTextSize(1);
  dma_display->setTextColor(dma_display->color444(0, 15, 15));
  dma_display->setCursor(2, 8);

  pixels.setPixelColor(0, LED_BLACK);
  pixels.setPixelColor(1, LED_BLACK);
  pixels.setPixelColor(2, LED_BLACK);

  switch (getGameMode()) {
    case GameMode::B_SHOOTING:     dma_display->print("B-SHOOTING"); break;
    case GameMode::CLASSIC:        dma_display->print("CLASSIC"); break;
    case GameMode::FLASH_BAN:      dma_display->print("FLASH BAN "); break;
    case GameMode::FLASH_BAN_EX:   dma_display->print("FLASH BAN-EX"); break;
    case GameMode::FLASH_BAN_B:    dma_display->print("FLASH BAN-B"); break;
    case GameMode::FLASH_BAN_EX_B: dma_display->print("F-BAN-EX-B"); break;
    case GameMode::SPEED_KING:     dma_display->print("SPEED KING"); break;
    case GameMode::SPEED_KING_X3:  dma_display->print("SPEED KING X3"); break;
    default: break;
  }

  dma_display->setTextColor(myRED);
  dma_display->setCursor(10, 20);
  dma_display->print(" READY!?");
  delayRunningStepper(1000);

  for (int i = 0; i < 2; i++) {
    pixels.setPixelColor(0, pixels.Color(50, 0, 0));
    pixels.setPixelColor(1, pixels.Color(50, 0, 0));
    pixels.setPixelColor(2, pixels.Color(50, 0, 0));
    pixels.show();
    if (i == 1) {
      // シグナル赤の2回目点灯と同時にスライダーの自動運転を開始する
      // (動き方はSETTINGSのMOT設定: SLIDE=往復/RANDOM=ランダム区画)
      stepper_motion_start(getMotionSetting());
    }
    delayRunningStepper(1000);
    pixels.setPixelColor(0, LED_BLACK);
    pixels.setPixelColor(1, LED_BLACK);
    pixels.setPixelColor(2, LED_BLACK);
    pixels.show();
    delayRunningStepper(1000);
  }

  dma_display->fillScreen(myBLACK);
  dma_display->setCursor(10, 12);
  dma_display->print(" FIGHT!!");

  pixels.setPixelColor(0, pixels.Color(0, 50, 0));
  pixels.setPixelColor(1, pixels.Color(0, 50, 0));
  pixels.setPixelColor(2, pixels.Color(0, 50, 0));
  pixels.show();
  delayRunningStepper(1000);
  pixels.setPixelColor(0, LED_BLACK);
  pixels.setPixelColor(1, LED_BLACK);
  pixels.setPixelColor(2, LED_BLACK);
  pixels.show();

  dma_display->fillScreen(myBLACK);

  if ((getGameMode() != GameMode::SPEED_KING) && (getGameMode() != GameMode::SPEED_KING_X3)) {
    dma_display->drawLine(2, 21, 61, 21, dma_display->color444(10, 10, 10));
    dma_display->setTextColor(myRED);

    if ((getGameMode() == GameMode::CLASSIC) || (getGameMode() == GameMode::FLASH_BAN) || (getGameMode() == GameMode::FLASH_BAN_B)) {
      dma_display->setTextSize(2);
      dma_display->fillRect(left, h, 36, fillH, myBLACK);
      dma_display->setCursor(left, largeH);
    } else {
      dma_display->setTextSize(1);
      dma_display->fillRect(left, h, 21, fillH, myBLACK);
      dma_display->setCursor(left, smallH);
    }
    dma_display->println(0);

    dma_display->setTextColor(myYELLOW);

    if ((getGameMode() == GameMode::CLASSIC) || (getGameMode() == GameMode::FLASH_BAN) || (getGameMode() == GameMode::FLASH_BAN_B)) {
      dma_display->setTextSize(1);
      dma_display->fillRect(40, h, 24, fillH, myBLACK);
      dma_display->setCursor(40, smallH);
    } else {
      dma_display->setTextSize(2);
      dma_display->fillRect(28, h, 36, fillH, myBLACK);
      dma_display->setCursor(28, largeH);
    }
    dma_display->println(0);

  } else {
    dma_display->setTextSize(1);

    dma_display->setTextColor(myRED);
    dma_display->setCursor(3, 3);
    dma_display->print("try: 0");

    dma_display->setTextColor(myWHITE);
    dma_display->setCursor(3, 13);
    dma_display->print("speed:");

    dma_display->setCursor(3, 23);
    dma_display->setTextColor(myYELLOW);
    dma_display->print("ave:");
  }

  activateGame();
}

void LCD_stopwatch() {
  // SPEED_KING/SPEED_KING_X3は試行回数ベースの独自表示(LCD_speedKing_idle等)を使うため
  // ストップウォッチは表示しない
  GameMode mode = getGameMode();
  if (mode == GameMode::SPEED_KING || mode == GameMode::SPEED_KING_X3) return;

  int sw = getStopwatch();
  if (sw > -1) {
    dma_display->setTextSize(1);
    dma_display->fillRect(48, 24, 16, 8, myBLACK);
    dma_display->setTextColor(myWHITE);
    dma_display->setCursor(48, 24);
    dma_display->println(sw);
  } else if (sw == -1) {
    // タイムアップしてもスライダーは止めない(停止はリスタート時とセレクト復帰時のみ)
    dma_display->setTextSize(1);
    dma_display->fillRect(42, 24, 22, 8, myBLACK);
    dma_display->setTextColor(myWHITE);
    dma_display->setCursor(42, 24);
    if ((getGameMode() == GameMode::CLASSIC) || (getGameMode() == GameMode::FLASH_BAN) || (getGameMode() == GameMode::FLASH_BAN_B)) {
      dma_display->println(getGameHitCount());
    } else {
      dma_display->println(getGamePoint());
    }
    decrementStopwatch();
  }
}

void LCD_shooting_idle() {
  const uint8_t left   = 2;
  const uint8_t h      = 2;
  const uint8_t fillH  = 16;
  const uint8_t smallH = 10;
  const uint8_t largeH = 4;

  dma_display->setTextColor(myRED);

  if ((getGameMode() == GameMode::CLASSIC) || (getGameMode() == GameMode::FLASH_BAN) || (getGameMode() == GameMode::FLASH_BAN_B)) {
    dma_display->setTextSize(2);
    dma_display->fillRect(left, h, 36, fillH, myBLACK);
    dma_display->setCursor(left, largeH);
  } else {
    dma_display->setTextSize(1);
    dma_display->fillRect(left, h, 21, fillH, myBLACK);
    dma_display->setCursor(left, smallH);
  }
  dma_display->println(getGameHitCount());

  dma_display->setTextColor(myYELLOW);

  if ((getGameMode() == GameMode::CLASSIC) || (getGameMode() == GameMode::FLASH_BAN) || (getGameMode() == GameMode::FLASH_BAN_B)) {
    dma_display->setTextSize(1);
    dma_display->fillRect(40, h, 24, fillH, myBLACK);
    dma_display->setCursor(40, smallH);
  } else {
    dma_display->setTextSize(2);
    dma_display->fillRect(28, h, 36, fillH, myBLACK);
    dma_display->setCursor(28, largeH);
  }
  dma_display->println(getGamePoint());

  dma_display->setTextSize(1);
  dma_display->fillRect(0, 24, 16, 8, myBLACK);
  dma_display->setTextColor(dma_display->color444(0, 20, 150));
  dma_display->setCursor(0, 24);

  if (isPointPositive()) {
    switch (getPt()) {
      case 0: dma_display->println("+0"); break;
      case 1: dma_display->println("+1"); break;
      case 2: dma_display->println("+2"); break;
      case 3: dma_display->println("+3"); break;
      default: break;
    }
  } else {
    switch (getPt()) {
      case 0: dma_display->println("+0"); break;
      case 1: dma_display->println("-1"); break;
      case 2: dma_display->println("-2"); break;
      case 3: dma_display->println("-3"); break;
      default: break;
    }
  }

  dma_display->setTextSize(1);
  dma_display->fillRect(17, 24, 24, 8, myBLACK);
  dma_display->setTextColor(dma_display->color444(0, 20, 150));
  dma_display->setCursor(17, 24);
  dma_display->println(getPower());
}

void LCD_speedKing_idle() {
  uint8_t cnt = getTryCount();
  if (cnt - 1) {
    dma_display->clearScreen();
    dma_display->fillScreen(myBLACK);
    dma_display->setTextSize(1);

    dma_display->setCursor(3, 3);
    dma_display->setTextColor(myRED);
    if (cnt < getSpeedKingTrials() + 1) {   // 試合回数はSETTINGSのTRY設定
      dma_display->print("try: ");
      dma_display->println(cnt - 1);
    } else {
      dma_display->print("FINISHED");
    }

    int buf = getSpeedTimerBuf();
    dma_display->setCursor(3, 13);
    dma_display->setTextColor(myWHITE);
    if (buf < 100) {
      dma_display->print("speed:0.");
      dma_display->print(buf);
    } else {
      dma_display->print("speed:");
      dma_display->print(buf / 100);
      dma_display->print(".");
      dma_display->print(buf % 100);
    }

    long sum = getSpeedTimerSum();
    dma_display->setCursor(3, 23);
    dma_display->setTextColor(myYELLOW);
    if ((sum / (cnt - 1)) < 100) {
      dma_display->print("ave:0.");
      dma_display->print(sum / (cnt - 1));
    } else {
      dma_display->print("ave:");
      dma_display->print(sum / (cnt - 1) / 100);
      dma_display->print(".");
      dma_display->print(sum / (cnt - 1) % 100);
    }
  }
}

void LCD_speedKingX_idle() {
  uint8_t cnt = getTryCount();
  if (cnt - 1) {
    dma_display->clearScreen();
    dma_display->fillScreen(myBLACK);
    dma_display->setTextSize(1);

    dma_display->setCursor(3, 3);
    dma_display->setTextColor(myRED);
    if (cnt < 21) {
      dma_display->print("try: ");
      dma_display->println(cnt - 1);
    } else {
      dma_display->print("FINISHED");
    }

    int buf = getSpeedTimerBuf();
    dma_display->setCursor(3, 13);
    dma_display->setTextColor(myWHITE);
    if (buf < 100) {
      dma_display->print("speed:0.");
      dma_display->print(buf);
    } else {
      dma_display->print("speed:");
      dma_display->print(buf / 100);
      dma_display->print(".");
      dma_display->print(buf % 100);
    }

    long sum = getSpeedTimerSum();
    dma_display->setCursor(3, 23);
    dma_display->setTextColor(myYELLOW);
    if ((sum / (cnt - 1)) < 100) {
      dma_display->print("ave:0.");
      dma_display->print(sum / (cnt - 1));
    } else {
      dma_display->print("ave:");
      dma_display->print(sum / (cnt - 1) / 100);
      dma_display->print(".");
      dma_display->print(sum / (cnt - 1) % 100);
    }
  }
}
