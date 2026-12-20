# FreshJam

**IchigoJamを作るのではなく、世の中にあるものをIchigoJamにする。**

FreshJamは、既製マイコンボードにIchigoJam BASICを搭載する
Headless BASIC環境です。専用基板は作りません（ファブレス方針）。
RP2040／RP2350系をはじめ、様々なマイコンボードへの展開を
予定しています。仕様は各マイコンボードに依存しますが、開発理念は
同一です。最初の開発対象は、比較的安価で入手性が良く、全I/Oに
アクセス可能というメリットからWeAct RP2350B Core Boardとしました。

独自命令はなるべく追加せず、既存のIchigoJam関連書籍の常識的な
読み替え範囲でプログラミングできることを開発理念としています。

多機能PC的な万能さは追究せず、ロボットや計測機材などの作品に
組み込んで沢山のモーターやサーボを動かす、多チャンネルで
センシングやロギングを行う、それらを組み合わせた自律的な制御を
行うことができることを目標としています。

仕様書はGitHub Pagesでも公開しています:
https://tanatata-rgb.github.io/FreshJam/

起動すると、USB CDC／UART0コンソールに次のタイトルが出ます。

```text
FreshJam BASIC 1.4.3 RP2350b
forked by TANAENG
OUT16 IN16 DAC8 ANA8  (+17)
PROG16KB / ARRAY5120 / FILES64
OK
```

## 特徴

- 独立ピン方式の多I/O: OUT16／IN16、DAC8（PIO 1bitシグマデルタ）／
  ANA8、双方向の17番ピン
- プログラム領域16KiB、配列17系統・合計5120要素
- SAVE／LOAD 64本（内蔵QSPIフラッシュ）
- USB CDC＋UART0同時コンソール（115200固定）。IJUtilMon／
  IJMonitor／IchigoTTYで32×24画面を再現可能
- UART1（外部機器用）、I2C 1系統、WS.LED、BEEP／PLAY
- ピン番号は8本単位の「ブロック配置」（OUT1〜8／DAC9〜16／IN9〜16／ANA1〜8）
- 全17ポート独立周期PWM（透過的PIO PWMアロケータ）

詳細は[仕様書](docs/specification.md)を参照してください。

## ピン配置

![FreshJam RP2350B ピン配置図](docs/pinmap.svg)

- OUT1〜4 = GP6,8,10,12、OUT5〜8 = GP7,9,11,13（右列下側ブロック）
- OUT9〜12／DAC9〜12 = GP14,16,18,20、OUT13〜16／DAC13〜16 = GP15,17,19,21（右列上側ブロック）
- IN1〜4／ANA1〜4 = GP40,42,44,46、IN5〜8／ANA5〜8 = GP41,43,45,47
- IN9〜12 = GP26,28,30,32、IN13〜16 = GP27,29,31,33
- IN17／OUT17 = GP34、SP = GP22、BTN = GP23（オンボードKEY）、
  WSLED = GP24、LED = GP25（オンボードLED）
- UART0 = GP0/GP1、I2C = GP2/GP3、UART1 = GP4/GP5
- 将来I2S: DATA = GP22（SP兼用）、BCK = GP35、LRCK = GP36（未実装）
- 将来SPI予備: GP37〜39（未実装）

ANA1〜8のピンはADCピンのため5V入力はできません。
DAC9〜16には外部RCフィルタ（推奨4.7kΩ＋0.1µF）が必要です。

## ファームウェアの書き込み

ビルド済みバイナリ（UF2）の配布は行いません。下記の手順でソースからビルドし、生成されたUF2を書き込んでください。

1. BOOTボタンを押しながらUSBを接続し、BOOTSELモードで起動する
2. マスストレージとして現れたドライブへ、ビルドで生成されたUF2をコピーする
3. 再起動後、USB CDC（またはUART0、115200bps）で接続する

プレーンなターミナルでは入力がエコーバックされないため、
ターミナル側でローカルエコーを有効にしてください
（IJMonitor／IJUtilMon／IchigoTTYでは不要です）。

## ビルド

### RP2350B実機版（`rp2350/`）

必要なもの: Pico SDK 2.x（RP2350対応）、Arm GCC
（`arm-none-eabi-gcc`）、CMake、Make。
Pico SDKは <https://github.com/raspberrypi/pico-sdk> から取得できます。

```sh
cd rp2350
cmake -S . -B build \
  -DPICO_SDK_PATH=/path/to/pico-sdk \
  -DPICO_TOOLCHAIN_PATH=/path/to/arm-none-eabi-toolchain
cmake --build build
```

出力は `build/FreshJam-rp2350.uf2` です。ボード定義は
`weact_studio_rp2350b_core`、プラットフォームは `rp2350-arm-s` です。
検証済み環境: Pico SDK 2.2.1、Arm GCC 14.3.0、CMake 3.28.3。
なお、picotoolが未導入の環境では初回cmake configure時に
picotoolを自動取得するため、ネットワーク接続が必要です。

### PCコンソール版（`pc/`）

必要なもの: Cコンパイラ、make、Python 3。

```sh
cd pc/console
make clean
make
make test
./FreshJam
```

## テスト

```sh
# PC版（21項目）
cd pc/console && make test

# RP2350B版ホスト試験（rp2350/ でビルド後）
cd rp2350
python3 tests/check_uf2.py     # UF2構造・スロット配置・ピン衝突
python3 tests/run_pin_tests.py # ブロック配置ピン表
python3 tests/run_dac_tests.py # DACシグマデルタ／パース模擬
```

## 構成

| ディレクトリ | 内容 |
|---|---|
| `rp2350/` | RP2350B実機版ソース |
| `pc/` | Phase 1 PCコンソール版（仮想I/O HAL） |
| `IchigoJam_P/` | 本家IchigoJam Pターゲット＋P+CDC試作（下記） |
| `docs/` | 仕様書・ピン配置図・移植ガイド |

## 実機検証状況

2026-12-19にUF2 v0.2で、デジタルOUT／IN全16ch、17番、PWM全17ポート独立周期の同時動作、並列DAC8ch、SP（BEEP／PLAY）とPWMの競合解消、17系統配列・エイリアス・COPY、ソフトウェアRESET、SAVE／LOAD、WS.LED、IchigoTTY接続を実機確認しました。起動時グリッチ、DACのRC経由定量測定、@ARUN抑止、UART1／I2C実デバイス、長時間稼働などは未確認です。詳細は[仕様書](docs/specification.md)第13章を参照してください。

2026-12-19に、build/を除いたソース一式からクリーンビルドし、生成UF2が実機確認済みv0.2とmd5一致することを確認しました（再現性確認）。

## P+CDC (IchigoJam P USB host/device switch)

FreshJamではRP2350のUSB CDCを使っていて、外付け部品なしに
PCのシリアルモニタから操作・プログラム転送ができ、とても便利でした。
この便利さを本家IchigoJam Pや他の派生プロジェクトにも
取り込んでいただきたく、ソースファイルのみですが、ここで紹介します。

本家IchigoJam PのUSBポートはキーボード用ホストですが、起動時の
BTN長押し（1秒超、基板のLED点滅）でUSBデバイス（CDCシリアルコンソール）
として起動できるようにする試作です。BTN短押しのファイル0自動起動と
通常起動のキーボード動作は従来どおりで、CDCモードでは自動起動を
無効化してプロンプトで起動します。

設計の詳細、ハマりどころ（TinyUSBのデバイス初期化が無言で
スキップされる問題など）、他機種への移植チェックリストは
[P+CDC移植ガイド](docs/pcdc-porting.md)にまとめました。
P+CDCのみ適用したIchigoJam Pをビルドするコマンド一式も
[同ガイドのビルド手順](docs/pcdc-porting.md#pcdcのみ適用したichigojam-pのビルド手順)
にあります。
他の派生ファームウェアへの採用も歓迎します。

本試作はビルド確認済みですが、実機確認はまだ完了していません
（試作・検証中）。ソースは`IchigoJam_P/`にあります。
ビルド済みバイナリの配布は行いません。

## ライセンスと商標

本ソフトウェアは、IchigoJam BASIC
（[IchigoJam/ichigojam-firm](https://github.com/IchigoJam/ichigojam-firm)）
を母体とする派生版で、MIT Licenseで公開します。
著作権表示は[LICENSE](LICENSE)を参照してください。

「IchigoJam」はjig.jpの登録商標です。本プロジェクトは
IchigoJam公式製品ではありません。名称・商標の扱いについては
仕様書の互換性・名称の章も参照してください。
