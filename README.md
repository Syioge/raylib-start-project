# raylib Starter

一个可直接构建和运行的 C + raylib 6.2 初始工程，包含 CMake 配置、VS Code 构建任务、
调试配置和最小窗口示例。

## 环境

- Windows 10/11
- CMake 3.15+
- MinGW-w64 GCC 和 GDB
- raylib 6.2 开发包，包含 `lib/cmake/raylib`
- VS Code（可选）；推荐安装 C/C++ 和 CMake Tools 扩展

默认 raylib 安装根目录为 `D:/game_engine_libraries/raylib`。如果 raylib 装在其他位置，
可在首次配置时传入自己的根目录。

## 构建与运行

在此工程目录打开 PowerShell：

```powershell
cmake -S . -B build -G "MinGW Makefiles" `
  -DCMAKE_BUILD_TYPE=Debug `
  -DRAYLIB_INSTALL_DIR="D:/game_engine_libraries/raylib"
cmake --build build --parallel
.\build\raylib_starter.exe
```

运行后会出现窗口，移动鼠标可以移动蓝色圆形，按 `Esc` 或关闭窗口退出。

## VS Code

1. 在 VS Code 中打开本目录。
2. 如果 raylib 不在默认位置，修改 `.vscode/tasks.json` 中的
   `RAYLIB_INSTALL_DIR` 参数。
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
│   └── README.md
├── src/
│   └── main.c
├── .gitignore
├── CMakeLists.txt
└── README.md
```

把自己的 C 源文件放进 `src/`，图片、音频等资源放进 `assets/`。添加其他 `.c` 文件后，
记得将其加入 `CMakeLists.txt` 的 `add_executable()`。
