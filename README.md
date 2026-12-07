# 21 Points — Blackjack

一个使用 C 和 raylib 制作的单人 21 点扑克牌游戏，使用 `assets/cards/` 中的牌面和
绿色桌布素材。包含下注、动画发牌、要牌、停牌、加倍、庄家软 17 点规则、黑杰克 3:2
赔付和回合结算。

## 环境

- Windows 10/11
- CMake 4.2+
- MinGW-w64 GCC 和 GDB
- raylib 6.2 开发包，包含 `lib/cmake/raylib`
- raygui 5.0，包含 `include/raygui.h` 和 `lib/cmake/raygui`
- Flecs，包含 `include/flecs.h` 和 `lib/cmake/flecs`
- Box2D 3.3，包含 `include/box2d` 和 `lib/cmake/box2d`
- VS Code（可选）；推荐安装 C/C++ 和 CMake Tools 扩展

默认 raylib 安装根目录为 `D:/game_engine_libraries/raylib`。如果 raylib 装在其他位置，
可在首次配置时传入自己的根目录。Flecs 默认安装根目录为
`D:/game_engine_libraries/flecs`，Box2D 默认安装根目录为
`D:/game_engine_libraries/box2d`，也可以通过 CMake 参数修改。

## 构建并安装 raygui

raygui 是单头文件库。此工程的 CMake 配置会将实现编译为静态库并安装为可由
`find_package(raygui 5.0 CONFIG)` 使用的包。首次构建本项目之前，在 raygui 源码目录运行：

```powershell
cmake -S . -B build -G "MinGW Makefiles" `
  -DCMAKE_BUILD_TYPE=Release `
  -DCMAKE_INSTALL_PREFIX="D:/game_engine_libraries/raygui" `
  -DRAYLIB_INSTALL_DIR="D:/game_engine_libraries/raylib"
cmake --build build --parallel
cmake --install build
```

## 构建与运行

在此工程目录打开 PowerShell：

```powershell
cmake -S . -B build -G "MinGW Makefiles" `
  -DCMAKE_BUILD_TYPE=Debug `
  -DRAYLIB_INSTALL_DIR="D:/game_engine_libraries/raylib" `
  -DRAYGUI_INSTALL_DIR="D:/game_engine_libraries/raygui" `
  -DFLECS_INSTALL_DIR="D:/game_engine_libraries/flecs" `
  -DBOX2D_INSTALL_DIR="D:/game_engine_libraries/box2d"
cmake --build build --parallel
.\build\raylib_starter.exe
```

启动后即可选择下注并开始游戏。鼠标、键盘和可选游戏手柄都能操作牌桌：

- 左右方向键、手柄方向键/左摇杆：调整下注；`Enter` / 手柄 Start：发牌或开始新一局。
- `Space` / 手柄 A：要牌；`S` / 手柄 B：停牌；`D` / 手柄 X：加倍（仅前两张牌时可用）。
- 鼠标滚轮缩放手牌，按住中键拖动视角；`F12` 截图；`F3` 显示/隐藏调试 HUD。
- `Esc`：打开退出确认框。牌桌主题支持预设色和自定义桌布颜色。
- 玩家要牌后达到 21 点或爆牌时自动结束操作；庄家会补牌至至少 17 点。
- 庄家爆牌或玩家点数更高时获胜，平局返还下注；黑杰克按 3:2 赔付。
- 发牌和胜负有音效与粒子反馈；音效可在牌桌控件中开关和调节音量。
- 玩家名称、胜负记录、连胜和最高筹码会保存到可执行文件旁的 `blackjack_profile.txt`；
  截图保存为 `blackjack_screenshot.png`。筹码耗尽后可以重新开始。

## 通过游戏源码学习

建议边玩边阅读 [`src/main.c`](./src/main.c)，从一局牌的流程追踪这些 C / 算法 / 图形 API：

- **C 语言建模**：`Game` 结构体聚合牌堆、手牌、筹码和动画状态；`GamePhase` / `RoundResult`
  枚举表达回合状态；定长数组保存 52 张牌；`handValue(const int *cards, ...)` 展示只读指针。
- **数据结构与算法**：`shuffleDeck()` 使用 Fisher–Yates 原地洗牌，时间复杂度 O(n)、额外空间
  O(1)；`handValue()` 先把 A 计为 11，再按需降为 1；牌 ID 用 0–51 编码花色与点数。
- **记录与容器**：最近 8 局结果用定长循环缓冲区保存，旧记录满时覆盖最早一局；raygui
  `GuiListViewEx` 可选择记录并查看双方点数。
- **游戏状态机**：`updateGame()`、`beginRound()`、`finishAnimation()` 连接发牌、玩家行动、
  庄家行动和结算；可追踪 enum 状态如何控制合法操作。
- **raylib 图形与输入**：`Camera2D` / `BeginMode2D()` 缩放和拖动手牌；`DrawTexturePro()`、
  混合模式、渐变圆形和圆环绘制胜利粒子；鼠标、键盘、游戏手柄和 `GetFrameTime()` 驱动游戏。
- **raylib 音频与文件**：用 `Wave` 采样数据合成牌声并调用 `LoadSoundFromWave()` 播放；
  `LoadFileText()` / `SaveFileText()` 读写玩家档案，`TakeScreenshot()` 保存截图。
- **raygui（直接用于玩法）**：`GuiSpinner` 下注、`GuiButton` 行动、`GuiToggle` 动画/音效、
  `GuiSliderBar` 音量、`GuiDropdownBox` 主题、`GuiColorPicker` 自定义桌布、`GuiTextBox`
  玩家名、`GuiListViewEx` 最近战绩、`GuiCheckBox` 调试、`GuiProgressBar` 牌靴进度和
  `GuiMessageBox` 退出确认；`GuiSetStyle()` 统一控件风格。

这里仍以 21 点为核心，将新增 API 放入实际玩法或反馈中，而非另开教程页。raylib 的 3D、
VR、网络和物理等 API 与牌桌无直接用途，因此不为了“覆盖数量”强行加入；可在源码中继续
练习牌组、状态机、粒子数组、文件格式和资源生命周期。

## VS Code

1. 在 VS Code 中打开本目录。
2. 如果库不在默认位置，修改 `.vscode/tasks.json` 中对应的 `*_INSTALL_DIR` 参数。
3. 按 `Ctrl+Shift+B` 配置并构建。
4. 按 `F5` 启动调试。

VS Code 调试配置默认使用 `D:/mingw64/bin/gdb.exe`。如果 MinGW 安装位置不同，修改
`.vscode/launch.json` 中的 `miDebuggerPath`。

## 工程结构

```text
raylib-starter/
├── .vscode/
│   ├── extensions.json
│   ├── launch.json
│   └── tasks.json
├── assets/
│   ├── cards/
│   ├── sound/
│   └── README.md
├── src/
│   ├── main.c
├── .gitignore
├── CMakeLists.txt
└── README.md
```

卡牌和桌布图片由 CMake 自动复制到可执行文件旁的 `assets/` 目录。
