# R2P2のコンソールパッチ

Tab5単体でR2P2のシェルと `irb` を使えるように、専用キーボードの入力と内蔵LCDの表示をPicoRubyのコンソールに接続します。USBシリアルからも同じシェルを操作できます。

[Rakefile](../Rakefile) の `rake setup` が [scripts/console.patch](../scripts/console.patch) を適用します。対象はR2P2-ESP32がサブモジュールとして参照するPicoRubyです。以下のファイル名は `vendor/R2P2-ESP32/components/picoruby-esp32/picoruby/` からの相対パスです。

## USBとキーボードの入力をまとめる

`mrbgems/picoruby-machine/ports/esp32/machine.c` の `stdin_reader_task` がUSBの受信に加えて [tab5_poll_keyboard](../main/main.cpp) を呼びます。PicoRubyの標準入力バッファは書き込み元が1つであることを前提としているため、両方の入力を同じタスクから `picorb_hal_stdin_push` に渡します。Ctrl+CやCtrl+Zも既存の処理を通ります。

- USB受信通知の待ち時間を100 msから10 msに短縮し、USBから入力がないときもキーを読み取ります。I²C処理を行うため、入力タスクのスタックを2 KiBから6 KiBに増やしています。
- LinuxでUSBを再接続した際、起動メッセージが端末から送り返されて入力欄に混じることがあります。最初の空でないUSB受信パケットが `ESP-ROM:esp32p4` で始まる場合に限り、そのパケット全体を破棄します。

キーボードのI²C設定は [main/main.cpp](../main/main.cpp)、キー名から制御文字への変換は [main/keyboard.cpp](../main/keyboard.cpp) にあります。キーボードにはLP I²Cを使い、Port AのI²C0をRubyから利用できるようにしています。

## LCDへの出力と端末の応答

同じ `machine.c` の `picorb_hal_write` が出力を `tab5_write` にも渡します。[内蔵端末](../main/terminal.cpp) が文字と制御シーケンスを処理し、LCD描画タスクが変化したセルを更新します。

PicoRubyのエディターは端末の状態やカーソル位置を問い合わせて表示サイズを決めます。PCが接続されていなくても応答できるように、内蔵端末が次の要求に答えます。

| 要求 | 応答 |
| --- | --- |
| `ESC [ 5 n` 端末の状態 | `ESC [ 0 n`（正常） |
| `ESC [ 6 n` カーソル位置 | `ESC [ 行 ; 列 R`（行・列は1始まり） |

表の空白は読みやすさのために入れています。各要求が単独の4バイトで出力されたときは、外部端末からも応答が返ってくるのを防ぐためUSBへの転送を省きます。

`picorb_hal_read_available` は内蔵端末の応答も確認し、`picorb_hal_getchar` は通常のキー入力より先に応答を返します。これに合わせて `mrbgems/picoruby-io-console/mrblib/io-console.rb` の `IO.get_cursor_position` から、問い合わせ直前に入力を最大100バイト捨てる処理を削除しました。行の再描画中に届いたキーも次の入力として残ります。

## Delキーによる編集

`mrbgems/picoruby-editor/mrblib/editor.rb` の行編集処理がDelキーの `ESC [ 3 ~` を認識し、`@buffer.delete` でカーソル位置の文字を削除します。Backspaceは従来どおりカーソルの直前の文字を削除します。

## 適用状態と動作の確認

プロジェクトのルートで次を実行します。

```sh
rake setup
pico=vendor/R2P2-ESP32/components/picoruby-esp32/picoruby
git -C "$pico" diff --stat
git -C "$pico" apply --reverse --check "$PWD/scripts/console.patch"
```

最後のコマンドはパッチを取り消せる状態かどうかだけを調べます。成功すると何も表示しません。`rake setup` もこの確認に成功すると適用をスキップします。依存先の更新後にパッチが適用できない場合は、`git -C "$pico" diff` でローカルの変更を確認し、上記3ファイルの差分を見直してください。

実機では、USBシリアル端末を開かずにシェルが起動することを確認します。専用キーボードで `pwxd` と入力し、左矢印を2回、Delを1回押して `pwd` に直します。Enterで `/home` が表示され、上矢印で `pwd` が呼び出せれば、入力・編集・再描画を一通り確認できます。

## 8Encoderデモの初期配置

[R2P2-ESP32用のパッチ](../scripts/main-task.patch) は、起動用のRubyファイルをCMake変数 `R2P2_MAIN_TASK` で指定できるようにします。未指定の場合は上流の `main_task.rb` を使います。

Tab5のビルドでは [scripts/main_task.rb](../scripts/main_task.rb) が上流の起動処理に [8enc.rb](../storage/home/8enc.rb) のソースを文字列として埋め込み、`build/tab5_main_task.rb` を生成します。`Shell.setup_system_files` がディレクトリを準備した直後に、`/home/8enc.rb` がなければ一時ファイルへ書き出し、成功後にリネームします。編集済みのファイルは保持し、削除した場合は次の起動時に復元します。ブラウザと `idf.py flash` のどちらでも同じ動作です。
