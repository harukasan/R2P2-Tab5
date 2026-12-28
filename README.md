# R2P2 for M5Stack Tab5

Tab5の内蔵LCDと[Tab5 Keyboard（A164）](https://docs.m5stack.com/ja/tab5/Tab5_Keyboard)で[PicoRubyのR2P2シェル](https://github.com/picoruby/R2P2-ESP32)を操作するESP-IDFプロジェクトです。USB-Cのシリアルと本体で同じシェルを共有します。

## 使い方

起動すると画面上部にキーボードの接続状態が表示されます。初回はLittleFSの初期化とシステムファイルの作成が終わるまで待ちます。`$>` が表示されたら以下を試せます。

```text
$> pwd
/home
$> irb
irb> 6*7
=> 42
irb> exit
$>
```

- 上下キーで履歴を選び、左右キーとBackspaceで編集します。Ctrl+Cで実行を中断します。AaとSymの動作はキーボードのファームウェアに従います。
- `Keyboard offline` の間は1秒ごとに再接続を試みます。Ext.Portの接触と、キーボードのI²Cアドレスが標準の `0x6D` かを確認してください。
- 内蔵LCDは横向きの80桁×21行です。シェルのカーソル移動・消去・スクロール・256色に対応し、端末サイズの問い合わせには本体が応答します。日本語表示は内蔵フォントの範囲です。
- USBシリアルは115200 bpsです。シリアル端末でも同じ操作ができます。外部端末のサイズを合わせると表示のずれを減らせます。

## Port A の Unit 8Encoder デモ

赤いPort Aに[M5Stack Unit 8Encoder](https://docs.m5stack.com/en/protocol/U153/I2C)を接続します。Tab5の `/home` に [8enc.rb](storage/home/8enc.rb) があれば、シェルで次のように起動できます。

```sh
./8enc.rb
```

画面に8個のつまみの累積カウントと押し込み状態、スイッチ値を表示します。`LIVE` の横の印が点滅していれば通信中です。`q` で終了します。デモはカウンターをリセットせず、LEDやアドレスも変更しません。

- Port Aは `ESP32_I2C0`、SDA=GPIO53、SCL=GPIO54、100 kHzです。キーボードはLP I²C、本体の内部機器はI²C1を使用します。
- 標準アドレスは `0x41` です。FW 1では複数ボタンの一括読み出しでバスが応答しなくなるため、ボタンは1バイト、カウントは1軸4バイトで個別に読みます。通信エラー後は自動再試行します。復帰しない場合はPort Aのケーブルを一度抜き差ししてください。

`storage/home/` はTab5の `/home/` に対応します。既存のLittleFSを保持するため、`idf.py flash` ではこのディレクトリを転送しません。初回やスクリプトの更新時には、ESP-IDF環境のPythonと下記の `PORT` を使用します。Tab5を空の `$>` プロンプトに戻し、シリアルモニターを閉じてから実行します。転送先は `/home/8enc.rb` で、同名のファイルは上書きします。転送中はキーボードに触れずにお待ちください。

```sh
python scripts/upload.py "$PORT" storage/home/8enc.rb
```

## 動作確認環境

[M5Stack Tab5](https://docs.m5stack.com/ja/core/Tab5) で動作を確認しました。使用した実機の仕様と周辺機器は以下のとおりです。

| 項目 | 仕様 |
| --- | --- |
| SoC | ESP32-P4（リビジョン v1.3） |
| フラッシュメモリ | 16 MB |
| PSRAM | 32 MB |
| ディスプレイ | 5インチ IPS液晶（横向きで1280×720ピクセル、ドライバーICはST7121） |
| キーボード | M5Stack Tab5 Keyboard（A164、Ext.Port接続） |
| 8Encoderデモ | M5Stack Unit 8Encoder（U153、Port A接続） |

## ビルド

`sdkconfig.defaults` はESP32-P4のリビジョン0.x/1.x用です。リビジョン3.x向けには使えません。

ESP-IDF v5.5.5のESP32-P4ツールチェーン、Ruby 4.0、Rake、ホスト用Cコンパイラ、Git、CMake、Ninjaを用意してください。ESP-IDFのPython環境を作成したときと同じバージョンのPythonを使います。

```sh
source "$HOME/works/esp/esp-idf/export.sh"  # インストール先に合わせて変更
rake setup
idf.py build
```

`rake setup` は [Rakefile](Rakefile) で指定したリビジョンのR2P2-ESP32、M5Unified、M5GFXと必要なサブモジュールを `vendor/` に取得し、PicoRubyにパッチを適用します。適用済みの環境でも再実行できます。変更の目的と確認方法は [R2P2のコンソールパッチ](docs/console-patch.md) にまとめています。

キーボードは[公式ファームウェア](https://github.com/m5stack/M5Tab5-Keyboard-Internal-FW)の文字モードを使用します。LP I²CのSDAはGPIO0、SCLはGPIO1です。

## 書き込みとバックアップ

書き込みで既存アプリとパーティションテーブルが置き換わります。USB-Cで接続し、[Tab5の公式手順](https://docs.m5stack.com/ja/core/Tab5)に従って、電源ボタンを緑色LEDが点滅するまで長押ししてから離します。複数の開発ボードを接続している場合はUSBシリアル番号で対象を選択してください。

```sh
ls -l /dev/serial/by-id/
PORT=/dev/serial/by-id/usb-Espressif_USB_JTAG_serial_debug_unit_XX:XX:XX:XX:XX:XX-if00
esptool.py --chip esp32p4 --port "$PORT" flash_id
```

リビジョンと容量を確認し、初回書き込み前に元のフラッシュを保存します。

```sh
mkdir -p -m 700 backup
esptool.py --chip esp32p4 --port "$PORT" --baud 921600 --after no_reset read_flash 0 0x1000000 "backup/tab5-$(date +%Y%m%d-%H%M%S).bin"
```

次のコマンドで書き込みます。ダウンロードモードから通常起動に戻すため、書き込み後にウォッチドッグリセットを使用します。

```sh
(cd build && esptool.py --chip esp32p4 --port "$PORT" --baud 921600 --after watchdog_reset write_flash @flash_args)
```

R2P2は `0xe00000` から1 MiBをLittleFSに使用します。初回にマウントできない場合はこの範囲をフォーマットします。同じパーティション構成で再度書き込むときはLittleFSを保持します。

元の状態に戻す場合に限り、同じ端末から取得した16 MiBのバックアップを指定します。復元時にはR2P2のファイルも上書きされます。

```sh
esptool.py --chip esp32p4 --port "$PORT" --baud 921600 --after watchdog_reset write_flash 0x0 backup/元のバックアップ.bin
```

## ホストテスト

```sh
g++ -std=c++17 -Wall -Wextra -Werror -I main main/keyboard.cpp main/terminal.cpp test/console.cpp -o /tmp/tab5-console-test
/tmp/tab5-console-test
```

## License

The original code in this project is released under the [MIT License](LICENSE.md).
Third-party libraries and fonts retain their own licenses.
When distributing the firmware, include the copyright notices and full license texts in [CREDITS.md](CREDITS.md).
