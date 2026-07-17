#pragma once

// Mode selection screen
// animateFrame=true でタイトル枠を一周なぞる起動アニメーション付きで表示
// slideDir: モード名スライドインの方向。+1=右から(デフォルト)、-1=左から(エンコーダー左回転時)
void display_select_mode(bool animateFrame = false, int slideDir = +1);

// Boot screens
void display_calibrating(const char* status = "...");  // ホーミング中の"calibrating"+進捗表示
void display_fatal_error(const char* msg);  // 致命的エラー表示(復帰しない前提)

// SETTINGS screen
// cursor: 選択中の行(0=MOT, 1=TH1, 2=TH2, 3=TH3)。editing=trueで値を黄色表示(編集中)
void display_settings(uint8_t cursor, bool editing);

// In-game screens
void LCD_shooting_startview();
void LCD_shooting_idle();
void LCD_speedKing_idle();
void LCD_speedKingX_idle();
void LCD_stopwatch();
