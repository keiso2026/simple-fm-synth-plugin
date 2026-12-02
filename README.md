# Simple FM Synth ― 2オペレーターFMシンセサイザー

JUCE 8 で作った、キャリア1つ＋モジュレーター1つの2オペレーターFM音源シンセサイザーです。

## このプラグインについて

- **名前**: Simple FM Synth（メーカー名: keiso、プラグインコード: SFMS）
- **形式**: VST3 と AU（Audio Unit）の両方をビルドします（＋ Standalone）
- **動作環境**: macOS 10.13（High Sierra）以降（Intel Mac）／ macOS 11（Big Sur）以降（Apple Silicon Mac）。ユニバーサルバイナリです。最低バージョンはビルド設定で 10.13 に固定しています（`CMAKE_OSX_DEPLOYMENT_TARGET=10.13`）

## FM音源の原理

```
モジュレーター（サイン波）─ FM変調 → キャリア（サイン波）→ 出力
   ↑ ADSRで「変調の深さ」が時間変化        ↑ ADSRで音量が時間変化
```

- 波形は両オペレーターともサイン波のみ。倍音は変調によって作ります
- キャリアのADSRは音量のエンベロープ、モジュレーターのADSRは**音色（明るさ）のエンベロープ**です。「弾いた瞬間だけ明るく、すぐ落ち着く」といったFMらしい音色変化は、モジュレーター側のADSRで作ります
- 周波数はHz固定ではなく、弾いた音程に対する**倍率（Ratio）**で指定します。整数比（1、2、3…）は倍音の揃った音、非整数比（1.5、2.5、3.5）は金属的・ベル的な音になります

## パラメーター

全パラメーターとも DAW からオートメーションできます。

| パラメーター | 範囲 | 初期値 | 説明 |
|---|---|---|---|
| Carrier Ratio | 0.5〜16（16ステップ） | 1 | キャリアの周波数倍率。1＝弾いた音程そのもの |
| Carrier Detune | -100〜+100 セント | 0 | キャリアの微調整 |
| Carrier ADSR | A/D/R 0.001〜5秒、S 0〜100% | 0.005 / 0.30 / 80% / 0.50 | 音量のエンベロープ |
| Modulator Ratio | 0.5〜16（16ステップ） | 2 | モジュレーターの周波数倍率 |
| Modulator Detune | -100〜+100 セント | 0 | モジュレーターの微調整 |
| Modulator ADSR | 同上 | 0.005 / 0.80 / 20% / 0.50 | 音色（変調の深さ）のエンベロープ |
| Mod Level | 0〜100% | 40% | 変調の深さ（FMインデックス）。音色の明るさの元 |
| Feedback | 0〜100% | 0% | モジュレーターの自己変調。サイン波がノコギリ波的に化けます |
| Vel FM | 0〜100% | 0% | ベロシティで変調の深さ（明るさ）も変える量 |
| Vel Vol | 0〜100% | 100% | ベロシティで音量を変える量。0%で音量固定 |
| Voice Mode | Poly（16音）/ Mono | Poly | Monoはラストノート優先・レガート対応 |
| Porta Time | 0〜1秒 | 0 | Mono時のポルタメント時間（0でOFF） |
| Porta Vel | 0〜100% | 0% | ベロシティでポルタメント時間を変える量（強く弾くと短く） |
| LFO Rate | 1〜10 Hz | 5 Hz | モジュレーションホイール（CC1）のビブラート速度。深さは最大±50セント |
| Master Vol | -24〜+12 dB | 0 dB | 最終音量 |
| Preset | Init / E.Piano / Bell / FM Bass / Glass Pad | Init | 切り替えたときだけオペレーター系の値を一括設定（Master Vol等は変わりません） |

- ピッチベンドは±2半音（FMシンセの標準範囲）で有効です
- PANICボタン／CC120・CC123で全音停止します
- エンベロープは自前のSimpleADSR（TrialSynth v1.1以降と同じ設計）で、発音中にパラメーターを変えても鳴りっぱなしになりません。再発音／ボイススティール時もクリックが出ないよう、エンベロープと位相を継続させます

## プリセット

| Preset | Car Ratio | Mod Ratio | Mod Level | Feedback | 想定 |
|---|---|---|---|---|---|
| Init | 1 | 2 | 40% | 0% | 標準の初期音 |
| E.Piano | 1 | 1 | 55% | 10% | 明るいアタックが落ち着くエレピ系（Vel FM 60%） |
| Bell | 1 | 3.5 | 70% | 0% | 非整数比の金属的なベル系、サステインなし |
| FM Bass | 1 | 1 | 65% | 35% | 短いモジュレーター包絡＋フィードバックのベース系 |
| Glass Pad | 1 | 2 | 30% | 15% | 遅いアタックと長いリリースのパッド系 |

## ビルドの仕組み

このプロジェクトを GitHub に置くと、`.github/workflows/build-mac.yml` により GitHub の Mac（macos-15 ランナー）が自動でビルドします。JUCE 本体はビルド時に自動でダウンロードされます。ワークフローには、ビルド後に `vtool -show-build` で最低 macOS バージョン（minos）を Intel／Apple Silicon 別に確認し、上限（Intel 10.13／Apple Silicon 11.0）を超えたら失敗させるステップが含まれています。

## 手順

### 1. Actions でビルドを実行する

- ファイルをアップロード（main ブランチへの push）すると自動でビルドが始まります
- 手動実行は、リポジトリの **Actions** タブ →「Build macOS plugin」→「Run workflow」

### 2. 成果物をダウンロードする

1. Actions タブで完了した実行（run）を開きます
2. ページ下部の **Artifacts** から `SimpleFMSynth-macOS` をダウンロードします（要GitHubログイン）
3. zip を展開すると、中に次の2つが入っています
   - `Simple FM Synth.vst3`
   - `Simple FM Synth.component`

### 3. Mac にインストールする

| ファイル | コピー先 |
|---|---|
| `Simple FM Synth.vst3` | `~/Library/Audio/Plug-Ins/VST3/` |
| `Simple FM Synth.component` | `~/Library/Audio/Plug-Ins/Components/` |

### 4. 隔離属性を外す（未署名ビルドのため必要）

ターミナルで次の2行を実行してください。

```sh
xattr -dr com.apple.quarantine ~/Library/Audio/Plug-Ins/VST3/"Simple FM Synth.vst3"
xattr -dr com.apple.quarantine ~/Library/Audio/Plug-Ins/Components/"Simple FM Synth.component"
```

### 5. DAW で確認する

1. Studio One などの DAW を起動します（起動時にスキャンされます）。すでに起動していた場合はプラグインの再スキャンを実行してください
2. 楽器一覧に **Simple FM Synth**（keiso 製）が表示されれば成功です
3. 音が出ること、プリセット5種、モジュレーターのRatio／ADSRで音色が変わること、Feedback、Mono／ポルタメント、PANIC を確認してください

## プロジェクト構成

```
.
├── CMakeLists.txt            ビルド設定（JUCE 8.0.10 を自動取得、最低macOS 10.13）
├── Source/
│   ├── PluginProcessor.h/.cpp  FM音源本体（2オペレーター＋SimpleADSR×2）とパラメーター／プリセット
│   └── PluginEditor.h/.cpp     画面（ADSRスライダー×8＋ノブ×10＋コンボ×4＋バージョン表示）
└── .github/workflows/
    └── build-mac.yml         GitHub Actions の自動ビルド設定（minos確認ステップ付き）
```

## 修正履歴

### v1.0.0（2026-11-30）初版

- 仕様書 v0.1 の「おすすめ全部入り」をユーザーが承認して制作
- 2オペレーターFM（各Ratio／Detune／ADSR）、Mod Level、Feedback、プリセット5種、Poly/Mono＋ポルタメント、Vel Vol／Vel FM／Porta Vel、ピッチベンド±2半音、モジュレーションホイール＝ビブラート、PANIC、マスターボリューム
- UI内のタイトルはプラグイン名のみ（デベロッパー名なし）。画面右下にバージョン表示

## ライセンス

Copyright (C) 2026 keiso

このプロジェクトはフリーソフトウェアです。GNU Affero General Public License v3.0（AGPL-3.0）の条件のもとで利用できます。全文は同梱の LICENSE ファイルをご覧ください。

フレームワークには JUCE 8 を使用しており、JUCE の AGPLv3 オープンソースライセンスのもとで利用しています。
