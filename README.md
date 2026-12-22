![glide4desk — Three monitors. One laptop.](docs/glide4desk.svg)

# glide4desk

ノートPCの一画面から家の複数モニターを行き来して使う Windows 向けクライアントです。

glide4desk は [Moonlight Qt](https://github.com/moonlight-stream/moonlight-qt) をベースにした非公式 fork です。[Sunshine](https://github.com/SunshineStream/Sunshine) が配信する画面を左右に切り替え、ポインターも移動先の画面へ移します。

[Windows で試す](#windows-で試す) · [設定ファイル](docs/glide4desk.ini) · [English guide](GLIDE4DESK.md) · [Moonlight のビルド資料](UPSTREAM.md#building)

## モニター切り替えと操作

中央の画面でコードを書き、左のブラウザーで資料を読み、右の画面で音楽を選びます。そうした複数モニターの環境を一台のノートPCから使いたくて作りました。

モニターは横に切り替え、移動先ではホスト側のいつものキーでワークスペースを縦に切り替えられます。標準の Shift + ホイール上 / 下のほか、設定を有効にすると Ctrl + Alt + → で右隣へ移り、右端でもう一度押すと左端へ戻ります。Shift + 左右は文字選択や日本語入力にそのまま使えます。

Sunshine が送る映像は一度に一画面です。Windows の D3D11VA 描画では切り替え直前のフレームを GPU に残し、次の画面へ約 210 ms かけてスライドしながら切り替えます。

| 操作 | 動き | 設定 |
| --- | --- | --- |
| Shift + ホイール上 / 下 | 左 / 右へ | 標準で有効 |
| Ctrl + Alt + ← / → | 左 / 右へ。長押しで連続移動 | `GLIDE4DESK_ARROWS=1` |
| マウスの戻る / 進む | 左 / 右へ | `GLIDE4DESK_BUTTONS=1` |
| 横スクロール | スクロール方向へ移動 | `GLIDE4DESK_SWIPE=1` |

マウスの戻る・進むや横スクロールを有効にすると、配信中はその入力をモニター移動に使うため、ブラウザーの履歴移動などアプリ側には届きません。

## Windows で試す

このリポジトリで公開しているのは **Windows クライアントのソースコード** です。Moonlight 公式の配布版にはこの fork の変更は含まれません。

1. クライアントから Sunshine の Desktop に接続し、Ctrl + Alt + Shift + F1 / F2 でモニターを切り替えられることを確認します。
2. 下の手順でこの fork をビルドし、公式版とは別のフォルダーに展開します。
3. [glide4desk.ini](docs/glide4desk.ini) を実行ファイルの隣に置きます。この設定例では Ctrl + Alt + ← / → だけを追加で有効にしています。
4. クライアントを起動して Desktop に接続し、Ctrl + Alt + → を押します。初めて使うプロファイルでは Sunshine とのペアリングが必要です。

<details>
<summary><strong>Windows x64 のビルド手順</strong></summary>

[ビルド要件](UPSTREAM.md#windows-build-requirements)に沿って、Qt 6 の MSVC x64 版、Visual Studio の C++ 開発環境、7-Zip を用意します。Git と 7-Zip が使える Qt のコマンドプロンプトで次のコマンドを実行します。

```bat
git clone --recurse-submodules https://github.com/tr4ube/glide4desk.git
cd glide4desk
powershell -NoProfile -File .\setup-deps.ps1
scripts\build-arch.bat release
```

ビルドスクリプトは `build\installer-x64-release\` に `MoonlightPortable-*.zip` を作ります。展開したフォルダー内の DLL やプラグインを残したまま、`Moonlight.exe` を起動してください。実行ファイルは `glide4desk.exe` に改名しても使えます。

通常モードでは公式版の Moonlight と設定・ペアリングを共有します。`portable.dat` があるポータブル版では専用の設定を使います。

</details>

## niri と組み合わせる

fork 単体の標準設定では F1 と F2 の二画面を手動で切り替えます。切り替えに合わせて niri のキーボードフォーカスも一緒に移すには、[ホスト名とキー割り当て](GLIDE4DESK.md#optional-niri-keyboard-focus)を設定します。

次の機能を使うには、Linux ホストに補助プログラムが必要です。**このリポジトリにはホスト側のプログラムは含まれていません**。

| 機能 | 動き |
| --- | --- |
| 三画面の循環 | 左から F3、F1、F2 の配置に対応します。左端を外すと二画面に戻ります。 |
| 自動追従 | 別画面のアプリが手前に来たり、ポインターが隣の画面へ移ったりすると、映像もそちらに切り替わります。 |
| アプリを探す | Ctrl + Alt + M で一覧を開きます。アプリ名を押すとその場所へ移動し、「ここに移す」を押すと今のワークスペースにウィンドウを呼び寄せます。 |

### Remote Mode の表示

補助プログラムと接続した状態で 16:10 のノートPCに 16:9 の映像を開くと、上下の余白に現在のモニターとワークスペースの位置を表示します。映像のサイズは変えず、余白が足りないときは表示を省きます。

![上段は左・中央・右のモニターと通信状態、下段は現在のワークスペースを示す](docs/letterbox.png)

*Windows 版の描画テストで模擬データを使い、上下のバーだけを並べた表示例です。*

## 開発とライセンス

[実装メモとテスト手順](GLIDE4DESK.md) · [入力と描画のテスト](tests/glide) · [バナーのソース](docs/glide4desk.svg)

glide4desk は [Moonlight Game Streaming Project](https://github.com/moonlight-stream/moonlight-qt) の成果をもとにした個人開発の fork です。映像のデコード、入力転送、ペアリングなどの基盤を作ってくださった Moonlight の開発者の皆さんに感謝します。

[GNU General Public License v3.0](LICENSE)
