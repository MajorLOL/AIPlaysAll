# Words and style for Japanese and Chinese

For everyone, human or AI, who translates a text of AIPlaysAll into Japanese (`ja.json`, `ja/`)
or Simplified Chinese (`zh.json`, `zh/`). One English word gets one translation everywhere:
a button has the same name in the texts that point to it.

Both languages started as machine translations (25 December 2026) that no native speaker has
read yet. Corrections are welcome; when a word of the list changes, change it here too.

## What stays as it is

- `%1`, `%2`, the tags (`<b>`, `<br>`, `<a href="...">`), the line breaks, addresses, file names,
  commands (`!join`), codes (`C2_02_MT_MOON`), units (ms, fps, GB) and the names of keys and of the
  buttons of a console (Ctrl, WASD, A, ZL, HOME, START).
- Names of products (AIPlaysAll, Pokémon Automation, Claude, Twitch, Discord, OBS, Raspberry Pi, Pico, ESP32,
  Joy-Con, Pro Controller...) and of programs and modes (Auto Story, AI Plays, Auto play, Co-op, Macro).
- An English word that the reader has to find on an English screen ("SEND GIFT" in Pokémon GO). For a setting of
  Android or Windows: the local name with the English in brackets, `USBデバッグ（USB debugging）`,
  `USB 调试（USB debugging）`. The same for the values of a list that show in English: `フシギダネ（Bulbasaur）`,
  `妙蛙种子（Bulbasaur）`.

## Japanese

- です・ます in sentences, 〜してください for what to do. Buttons, tabs and short labels are a noun or a する-verb
  without 。 (保存, 接続テスト). No あなた.
- Full-width 、。「」（）：！？, half-width digits and Latin letters, no space between Japanese and Latin.
  Three dots are `...`. Long vowels are written: コントローラー, サーバー, フォルダー.
- A button or page of AIPlaysAll in a sentence: 「開始」.

## Simplified Chinese

- The reader is 你. Buttons, tabs and short labels without 。 (保存, 测试连接).
- Full-width ，。：；（）“”！？, one half-width space between Chinese and Latin letters or digits
  (使用 USB 连接), none beside a full-width mark. Three dots are `…`.
- A button or page of AIPlaysAll in a sentence: “开始”.

## Word list

| English | Japanese (`ja`) | Simplified Chinese (`zh`) |
|---|---|---|
| program (of AIPlaysAll) | プログラム | 程序 |
| run (noun: one run of a program) | 実行 | 运行 |
| start / stop a program | 開始 / 停止 | 开始 / 停止 |
| the console | ゲーム機 (Switch only: Switch本体 or Switch) | 主机 |
| Nintendo Switch, Switch, Switch 2 | Nintendo Switch, Switch, Switch 2 | same, Latin |
| board, microcontroller | マイコンボード (short: ボード only when clear), マイコン | 开发板（short: 板子 never）, 微控制器 |
| capture card | キャプチャーボード | 采集卡 |
| controller (gamepad) | コントローラー | 手柄 |
| virtual controller | 仮想コントローラー | 虚拟手柄 |
| button | ボタン | 按键 (on a console/controller), 按钮 (on screen) |
| stick | スティック | 摇杆 |
| picture (video of the console) | 映像 | 画面 |
| picture (image file, screenshot) | 画像 | 图片 |
| black picture | 真っ黒な映像 | 黑屏 |
| overlay | オーバーレイ | 叠加层 |
| stream, to stream | 配信, 配信する | 直播 |
| viewer | 視聴者 | 观众 |
| chat | チャット | 聊天 |
| detour (viewers vote on something to do) | 寄り道 | 绕道 |
| vote | 投票 | 投票 |
| commentary, commentator | 実況 | 解说 |
| installation (one of several copies of AIPlaysAll side by side, each with its own settings) | インスタンス | 实例 |
| installations overview | インスタンス一覧 | 实例总览 |
| to install | インストールする | 安装 |
| build (version of AIPlaysAll) | ビルド | 版本 |
| update | アップデート | 更新 |
| settings | 設定 | 设置 |
| setup (first-start wizard) | セットアップ | 设置向导 |
| option (of a program) | オプション | 选项 |
| save (in the game), to save | セーブ, セーブする | 存档 |
| to save (settings, a file) | 保存する | 保存 |
| checkpoint, segment (of Auto Story) | チェックポイント, 区間 | 检查点, 段落 |
| reset (soft reset the game) | リセット | 重置 |
| log | ログ | 日志 |
| test log | テストログ | 测试日志 |
| debug report | デバッグレポート | 调试报告 |
| error | エラー | 错误 |
| experimental | 実験的 (label: 実験的) | 实验性 |
| phone | スマホ | 手机 |
| cable, dock, adapter, converter | ケーブル, ドック, アダプター, 変換器 | 线, 底座, 适配器, 转换器 |
| port (USB socket / COM port / network port) | ポート | 接口 / 端口 / 端口 |
| firmware, to flash | ファームウェア, 書き込む | 固件, 刷写 |
| driver | ドライバー | 驱动程序 |
| modded Switch, custom firmware | 改造済みSwitch, カスタムファームウェア | 已破解的 Switch, 自制固件 |
| address (network) | アドレス | 地址 |
| password, passphrase, token, API key, stream key | パスワード, パスフレーズ, トークン, APIキー, ストリームキー | 密码, 口令, 令牌, API 密钥, 串流密钥 |
| token(s) (AI usage) | トークン | token |
| the AI, model, local model | AI, モデル, ローカルモデル | AI, 模型, 本地模型 |
| tile (of a game, on the start page) | タイル | 磁贴 |
| wait time, delay | 待ち時間, 遅延（latency）/待ち時間（pause） | 等待时间, 延迟 |
| reaction time | 反応時間 | 反应时间 |
| frame, frames per second | フレーム, fps | 帧, fps |
| HOME menu | HOMEメニュー | HOME 菜单 |
| sleep mode, wake | スリープ, スリープ解除 | 休眠, 唤醒 |
| notification | 通知 | 通知 |
| spare account | サブアカウント | 小号 |
| ban | BAN（アカウント停止） | 封号 |
| shiny (Pokémon), shiny hunt | 色違い, 色違い探し | 异色, 刷异色 |
| shiny sound | 色違いの音 | 异色音效 |
| encounter, wild Pokémon | 遭遇, 野生のポケモン | 遭遇, 野生宝可梦 |
| battle, trainer battle | バトル, トレーナー戦 | 对战, 训练家对战 |
| party, box, bag, item | 手持ち, ボックス, バッグ, どうぐ | 队伍, 盒子, 包包, 道具 |
| Pokédex | ポケモン図鑑（図鑑） | 宝可梦图鉴（图鉴） |
| Pokémon Center, Poké Mart, Gym, Badge | ポケモンセンター, フレンドリィショップ, ジム, ジムバッジ | 宝可梦中心, 友好商店, 道馆, 徽章 |
| Elite Four, Champion, League | 四天王, チャンピオン, ポケモンリーグ | 四天王, 冠军, 宝可梦联盟 |
| Poké Ball, Great Ball, Ultra Ball, Master Ball | モンスターボール, スーパーボール, ハイパーボール, マスターボール | 精灵球, 超级球, 高级球, 大师球 |
| Potion, Super P., Hyper P., Max P., Full Restore, Revive, Max Revive | キズぐすり, いいキズぐすり, すごいキズぐすり, まんたんのくすり, かいふくのくすり, げんきのかけら, げんきのかたまり | 伤药, 好伤药, 厉害伤药, 全满药, 全复药, 活力碎片, 活力块 |
| Berry, Repel, Rare Candy, TM, HM | きのみ, むしよけスプレー, ふしぎなアメ, わざマシン, ひでんマシン | 树果, 除虫喷雾, 神奇糖果, 招式学习器, 秘传学习器 |
| egg, to hatch, Day Care, breeding | タマゴ, ふ化, そだてや, 孵化厳選/タマゴ作り | 蛋, 孵化, 饲育屋, 培育 |
| level, EXP, nature, ability, IVs, EVs, PP, move | レベル, 経験値, せいかく, とくせい, 個体値, 努力値, PP, わざ | 等级, 经验值, 性格, 特性, 个体值, 努力值, PP, 招式 |
| starter | 最初のポケモン（御三家） | 初始宝可梦 |
| legendary | 伝説のポケモン | 传说的宝可梦 |
| raid, Max Raid, den, Dynamax Adventure / Max Lair, Tera Raid | レイド, マックスレイドバトル, 巣穴, ダイマックスアドベンチャー, テラレイドバトル | 团体战, 极巨团体战, 巢穴, 极巨大冒险, 太晶团体战 |
| outbreak, sandwich, picnic, Union Circle | 大量発生, サンドウィッチ, ピクニック, ユニオンサークル | 大量出现, 三明治, 野餐, 联机圈 |
| RNG manipulation, seed, advances, TID, SID | 乱数調整, シード, 消費数, 表ID（TID）, 裏ID（SID） | 乱数, 种子, 推进数, 表 ID（TID）, 里 ID（SID） |
| Gym Leader, rival, Team Rocket | ジムリーダー, ライバル, ロケット団 | 道馆馆主, 劲敌, 火箭队 |
| Game Corner, Safari Zone, slot machine | ゲームコーナー, サファリゾーン, スロット | 游戏城, 狩猎地带, 老虎机 |
| Pokémon GO: GO Battle League, Team GO Rocket, gift, friend, raid, PokéStop, buddy, Stardust | GOバトルリーグ, GOロケット団, ギフト, フレンド, レイドバトル, ポケストップ, 相棒, ほしのすな | GO 对战联盟, GO 火箭队, 礼物, 好友, 团体战, 宝可补给站, 伙伴, 星星沙子 |

Pokémon, moves, items, places, characters: the official Japanese / official Simplified Chinese names (Mainland/2016+ official names: 妙蛙种子, 小火龙, 杰尼龟, 皮卡丘, 卡比兽).

Names of games: FireRed and LeafGreen = ja ファイアレッド・リーフグリーン, zh 火红／叶绿. Ruby/Sapphire/Emerald = ルビー・サファイア・エメラルド, 红宝石／蓝宝石／绿宝石. Sword/Shield = ソード・シールド, 剑／盾.
Brilliant Diamond/Shining Pearl = ブリリアントダイヤモンド・シャイニングパール, 晶灿钻石／明亮珍珠. Legends: Arceus = Pokémon LEGENDS アルセウス, 宝可梦传说 阿尔宙斯. Scarlet/Violet = スカーレット・バイオレット, 朱／紫.
Legends: Z-A = Pokémon LEGENDS Z-A, 宝可梦传说 Z-A. Let's Go Pikachu/Eevee = Let's Go! ピカチュウ・イーブイ, Let's Go！皮卡丘／伊布. Pokémon HOME, Pokémon GO: unchanged. Animal Crossing: New Horizons = あつまれ どうぶつの森, 集合啦！动物森友会.
"Pokémon" alone = ポケモン, 宝可梦.
But a text that is ONLY the name of a game as it stands on its tile ("Pokémon Sword and Shield") = the localised name: ja ポケットモンスター ソード・シールド, zh 宝可梦 剑／盾.
