# build_sketch

这里只是为了给 **arduino-cli** 一个合法 sketch 壳：

- arduino-cli 要求 sketch 目录里有同名 `.ino` 文件，且 `src/` 下的 `.cpp` 会被递归编译；
- 真正的代码全在仓库根目录的 `src/`，本目录下的 `src` 只是一个目录联接（junction），由 `tools/build.ps1` 自动创建，**不要提交**。

所以正常流程是：

```powershell
powershell tools/build.ps1
```

脚本会自动重建 `build_sketch/weather_epd/src` 联接、编译并把整片镜像写到 `firmware/`。

如果你更喜欢 PlatformIO，直接用根目录的 `platformio.ini`（`pio run -e weather`），不需要这个目录。
