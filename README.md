# CARDSTORM | Tabletop Survivors

一款以扑克牌桌为战场的 2D 街机生存游戏。移动、冲刺并自动攻击不断涌来的牌面敌人，
收集经验升级武器，尽可能撑过更多波次。游戏用 C 和 raylib/raygui 实现；学习内容直接
融入游戏模拟、界面、输入和资源管理，不另设教程页面。

## 开始游戏

### 环境

- Windows 10/11
- CMake 4.2+
- MinGW-w64 GCC 和 GDB
- raylib 6.2，包含 `lib/cmake/raylib`
- raygui 5.0，包含 `lib/cmake/raygui`
- VS Code（可选）；推荐安装 C/C++ 和 CMake Tools 扩展

默认 raylib 和 raygui 安装根目录分别为
`D:/game_engine_libraries/raylib` 和 `D:/game_engine_libraries/raygui`。

raygui 是单头文件库。若尚未安装本工程使用的 CMake 包，可在 raygui 源码目录运行：

```powershell
cmake -S . -B build -G "MinGW Makefiles" `
  -DCMAKE_BUILD_TYPE=Release `
  -DCMAKE_INSTALL_PREFIX="D:/game_engine_libraries/raygui" `
  -DRAYLIB_INSTALL_DIR="D:/game_engine_libraries/raylib"
cmake --build build --parallel
cmake --install build
```

### 配置、构建和运行

在工程根目录运行：

```powershell
cmake -S . -B build -G "MinGW Makefiles" `
  -DCMAKE_BUILD_TYPE=Debug `
  -DRAYLIB_INSTALL_DIR="D:/game_engine_libraries/raylib" `
  -DRAYGUI_INSTALL_DIR="D:/game_engine_libraries/raygui"
cmake --build build --parallel
.\build\raylib_starter.exe
```

### 操作

- **移动**：WASD、方向键、手柄左摇杆/方向键。
- **冲刺**：`Space`、鼠标右键、手柄 A（底部按键）或触屏双击。
- **瞄准**：按住鼠标左键瞄准；不手动瞄准时自动攻击最近的敌人。
- **触屏移动**：触摸屏幕左侧并拖动。
- **暂停/继续**：`P` 或 `Esc`；暂停面板可以调整实时设置。
- **其他**：`F3` 调试信息，`F11` 全屏，`F12` 截图；将 PNG/JPEG 拖入窗口可替换玩家卡牌头像。

在开始界面可选择难度、武器、出生点、桌布主题和玩家名称。升级时选择强化攻击、提升射速
或恢复并增加生命上限。第 5 波及其倍数会出现 Boss。

玩家档案（最佳分数、最佳波次和最近 8 局）保存到程序旁的
`cardstorm_profile.txt`；截图保存为 `cardstorm_screenshot.png`。构建会自动把 `assets/`
复制到可执行文件旁。

## 用游戏学习

推荐从 [src/main.c](./src/main.c) 的输入与主循环开始，再对照
[src/game.c](./src/game.c) 中的模拟逻辑。

- **C 语言与数据建模**：[src/game.h](./src/game.h) 用枚举表示状态机和武器模式，用结构体
  组合玩家、敌人、弹丸、经验球和粒子；固定容量数组提供简单、可预测的实体存储。
- **算法与更新循环**：[src/game.c](./src/game.c) 展示向量运算、归一化移动、世界边界限制、
  最近目标搜索、圆形碰撞、定时刷怪、弹丸命中、经验吸附和升级。`GameUpdate()` 统一推进
  模拟，使用有限 `delta` 避免长帧导致的位置突变。
- **raylib 绘制与资源**：`Camera2D`、纹理区域重复、`DrawTexturePro()`、形状/渐变、混合、
  `RenderTexture2D` 小地图、GLSL 着色器回退、图片调整与纹理上传、截图和资源释放。
- **raylib 输入与运行时**：键盘、鼠标、手柄轴/按键、触屏和手势、全屏、帧时间、随机数、
  文件拖放、目录切换以及合成 `Wave` 并播放 `Sound`。
- **raygui 界面**：`GuiTabBar`、`GuiGrid`、`GuiListViewEx`、`GuiTextBox`、`GuiSpinner`、
  `GuiToggleGroup`、`GuiToggle`、`GuiCheckBox`、`GuiSliderBar`、`GuiDropdownBox`、
  `GuiColorPicker`、`GuiProgressBar`、`GuiMessageBox`、`GuiStatusBar`、`GuiGroupBox` 和
  `GuiSetStyle()`。这些控件用于实际的开始设置、战绩、暂停和升级交互。
- **文件与错误处理**：`LoadFileText()` / `SaveFileText()` 保存玩家档案；资源加载失败会明确
  记录日志或使用可用的降级路径，例如 shader、音频和小地图不可用时仍可继续游戏。

raylib 是大型通用库，包含平台、网络、视频、3D 等与本游戏无关的接口；raygui 也有面向
其他产品场景的控件。项目优先把适合 2D 生存玩法的 API 用在真实功能中，不为调用数量
强行加入无关功能，因此不声称覆盖全部 API。

## 测试

配置时默认启用 CTest。构建后运行核心模拟测试：

```powershell
ctest --test-dir build --output-on-failure
```

测试覆盖开局与移动、冲刺和边界、分数计算及升级选择。

## VS Code

1. 在 VS Code 中打开本目录。
2. 如果库安装位置不同，修改 `.vscode/tasks.json` 中的 `*_INSTALL_DIR` 参数。
3. 按 `Ctrl+Shift+B` 配置并构建；按 `F5` 启动调试。

调试配置默认使用 `D:/mingw64/bin/gdb.exe`；如安装路径不同，修改
`.vscode/launch.json` 中的 `miDebuggerPath`。

## 工程结构

```text
raylib-starter/
├── .vscode/
├── assets/
│   ├── cards/
│   ├── shaders/
│   └── README.md
├── src/
│   ├── game.c
│   ├── game.h
│   └── main.c
├── tests/
│   └── game_test.c
├── CMakeLists.txt
└── README.md
```
