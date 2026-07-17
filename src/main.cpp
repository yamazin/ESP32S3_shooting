#include "config.h"
#include "globals.h"
#include "display_scheduler.h"
#include "system_control.h"
#include "game_logic.h"
#include "display.h"
#include "switch_scan.h"
#include "sensor.h"
#include "LED_idle.h"
#include "encoder.h"
#include "stepper.h"
#include "colors.h"
#include "settings.h"

MatrixPanel_I2S_DMA *dma_display = nullptr;

//800kHzでNeoPixelを駆動
Adafruit_NeoPixel pixels(NUMPIXELS, LED_NEOPIXEL, NEO_GRB + NEO_KHZ800);

//----------------MAIN変数定義-------------------------------
static unsigned int interrupt_count = 0;
static uint32_t count100u = 0;

//100us割り込み設定
hw_timer_t * timer = NULL;
void IRAM_ATTR onTimer() {
  interrupt_count++;

  /*************************/
  /*    100usチェッカー     */
  /*************************/
  if (interrupt_count % 10000 == 0) {
    count100u = micros();
  }

  if(isSwScanEnabled()){
    //momentary switchの監視 500usに1回  2us程度
    if (interrupt_count % 5 == 0) {
        switch_scan_int();
    }
    //ロータリーエンコーダーの監視 200usに1回(早回しの取りこぼし防止)
    if (interrupt_count % 2 == 0) {
        encoder_scan_int();
    }
  }

  //speedKing modeでの10msカウント 100で1秒　10秒で打ち切り
  if((getGameMode() == GameMode::SPEED_KING) || (getGameMode() == GameMode::SPEED_KING_X3)) {
    if(interrupt_count % 100 == 0){
      if((speedTimerFlag == 1) && (speedTimer > 0)){ //カウントダウン処理
        speedTimer--;
      } else if((speedTimerFlag == 2) && (speedTimer < 1000)){ //カウントアップ処理
        speedTimer++;
      }
    }
  }

  //ストップウォッチ処理
  if (isStopwatchEnabled()) {
    if (interrupt_count % 10000 == 0) {
      requestDraw(TASK_STOPWATCH);
      decrementStopwatch();
    }
  }
}

void setup() {
  //シリアル初期化
  Serial.begin(115200);

  //ピン設定
  pinMode(BUTTON_PIN, INPUT_PULLUP);  // Digital input with pull-up resistors (normal high)
  encoder_setup();

  //ゲーム全般設定をNVSから復元(スライダー動作モード・ポイント閾値)
  settings_load();

  delay(200);

  pixels.begin(); //NeoPixelを開始
  pixels.setPixelColor(0, LED_BLACK);
  pixels.setPixelColor(1, LED_BLACK);
  pixels.setPixelColor(2, LED_BLACK);
  pixels.show();   //LEDに色を反映
  delay(200);

  //タイマー割り込み開始　100us
  //https://lang-ship.com/blog/work/esp32-timer/
  timer = timerBegin(1, 80, true);
  timerAttachInterrupt(timer, &onTimer, true);
  timerAlarmWrite(timer, 100, true);
  timerAlarmEnable(timer);
  delay(200);

  // Module configuration
  // ESP32-S3版ピンマップ(config.h)を明示指定
  HUB75_I2S_CFG::i2s_pins hub75_pins = {
    HUB75_R1_PIN, HUB75_G1_PIN, HUB75_B1_PIN,
    HUB75_R2_PIN, HUB75_G2_PIN, HUB75_B2_PIN,
    HUB75_A_PIN, HUB75_B_PIN, HUB75_C_PIN, HUB75_D_PIN,
    HUB75_E_PIN,  // E pinは1/32スキャン(64px高)パネル専用。32px高(1/16スキャン)では不要のため-1
    HUB75_LAT_PIN, HUB75_OE_PIN, HUB75_CLK_PIN
  };
  HUB75_I2S_CFG mxconfig(
    PANEL_RES_X,   // module width
    PANEL_RES_Y,   // module height
    PANEL_CHAIN,   // Chain length
    hub75_pins
  );

  // クロック位相: falseで確定(2026-07実機検証)。trueだと白文字のストローク境界に
  // 緑/青のフリンジ(ラッチ境界の色化け)が出る。latch_blanking=4との組み合わせで完全解消
  mxconfig.clkphase = false;
  mxconfig.driver = HUB75_I2S_CFG::FM6126A;
  // LAT信号切替前後のOEブランキングを増やしてラッチ境界のゴースト/ノイズを抑制
  // (デフォルト1、最大4。白文字に緑/青のフリンジが出る場合は増やす)
  mxconfig.latch_blanking = 4;

  // Display Setup
  dma_display = new MatrixPanel_I2S_DMA(mxconfig);
  dma_display->begin();
  dma_display->setBrightness8(PANEL_BRIGHTNESS); //0-255 (config.hで調整)

  // Adafruit GFXのデフォルトのテキスト折り返しを無効化。
  // 有効なままだと、画面右端を超えて描画したテキストが次の行(パネル下端の
  // 見えない領域)に折り返され、その一部が下端2pxにゴミとして見えてしまう
  // (セレクト画面のスライドインアニメーションで確認済み)。
  dma_display->setTextWrap(false);

  randomSeed(esp_random());

  // ステッピングモーター初期化 + ホーミング(ブロッキング)
  // ホーミング中は"calibrating..."を表示し、完了したらモード選択画面へ遷移する
  display_calibrating();
  stepper_setup();
  stepper_homing();

  display_select_mode(true); // 起動時のみ枠を一周なぞるアニメーション付き
  delay(200);

  sensor_setup();
  delay(200);

  setSwScanEnable(true);
  delay(200);
}

void loop() {
  sensor_idle();
  switch_push();
  switch_hold();
  encoder_idle();
  stepper_idle();
  if(isSelectViewActive()){
    LED_shooting_idle();
  } else {
    // 各モード固有の非描画処理（フラグ更新など）
    if (isGameActive()) {
      switch(getGameMode()){
        case GameMode::B_SHOOTING: hit_idle(); break;
        case GameMode::CLASSIC: hit_idle(); break;
        case GameMode::FLASH_BAN: flashban_func_idle(); break;
        case GameMode::FLASH_BAN_EX: flashbanex_func_idle(); break;
        case GameMode::FLASH_BAN_B: flashban_func_idle(); break;
        case GameMode::FLASH_BAN_EX_B: flashbanex_func_idle(); break;
        case GameMode::SPEED_KING: speedKing_func_idle(); break;
        case GameMode::SPEED_KING_X3: speedKingX_func_idle(); break;
        default: break;
      }
    }

    // LED処理（描画とは別系統）
    GameMode m = getGameMode();
    if(m >= GameMode::FLASH_BAN && m <= GameMode::FLASH_BAN_EX_B) {
      LED_flashban_idle();
    } else {
      LED_shooting_idle();
    }

    // ディスプレイの更新（優先度とタイムスライスに基づく）
    updateDisplay();
  }
}
