# Assets

放置程序使用的图片、字体和音频文件：

- `cards/`：卡牌和桌面图片。
- `sound/`：音频文件。

CMake 构建时会将整个 `assets/` 目录复制到可执行文件旁边。直接使用相对于程序工作目录的
资源路径即可；从工程根目录或可执行文件目录运行时都可以这样加载：

```c
Texture2D card = LoadTexture("assets/cards/Clubs_1.png");
Sound sound = LoadSound("assets/sound/key.wav");
```

当前 `sound/key.wav` 是 0 字节占位文件，不能直接加载；游戏目前不依赖音频文件。
如果后续要将其用作游戏音效，请先替换为有效音频。
如果从其他目录启动程序，应先将工作目录设为包含 `assets/` 的目录。
使用完资源后，在退出前调用对应的释放函数，例如 `UnloadTexture()`、`UnloadFont()` 和
`UnloadSound()`。添加或更新资源后重新构建，构建目标会同步整个 `assets/` 目录。
