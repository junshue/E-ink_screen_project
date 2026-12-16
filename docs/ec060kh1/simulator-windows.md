# Windows 桌面模拟器构建说明

CrossMux 的桌面模拟器（`[env:simulator]`，平台 `native` + SDL2）上游只面向 Linux/macOS。
本 fork 增加了 Windows 宿主兼容层，使模拟器可以在本机 Windows 上编译运行。

## 1. 本机已搭建的工具链

| 组件 | 位置 | 说明 |
|---|---|---|
| PlatformIO（pioarduino 6.2.0） | 仓库内 `.venv/` | `python -m venv .venv` + `pip install pioarduino==6.2.0` |
| GCC 16.2（MinGW-w64） | `C:\123\_tools\msys64\msys64\mingw64\bin` | 来自 MSYS2 基础包 + TUNA 镜像的 `mingw-w64-x86_64-gcc` |
| SDL2 2.30.9（MinGW 开发库） | `C:\123\_tools\SDL2-2.30.9\x86_64-w64-mingw32` | 从 libsdl.org 下载 |
| `sdl2-config` 垫片 | `C:\123\_tools\bin\sdl2-config.bat` | 输出 Windows 版 SDL2 的 cflags/libs |
| `python3` 垫片 | `C:\123\_tools\bin\python3.bat` | 指向 `.venv\Scripts\python.exe`，供 platformio.ini 中 `!python3` 使用 |
| 备用 GCC 16.2（UCRT） | `C:\123\_tools\mingw64-16.2` | 用户提供的 winlibs 包（`x86_64-16.2.0-release-posix-seh-ucrt-rt_v14-rev1`）复制而来；当前构建使用上面的 MSYS2 GCC 16.2（MSVCRT，与 SDL2 库一致），此包留作备用 |

> 本机原有的 `C:\mingw64` 是 GCC 8.1，缺少 C++20 的 `<span>` 和 `constexpr std::find`，
> 无法编译 CrossMux，所以改用上述 GCC 16.2。`C:\mingw64` 可以保留不动。

## 2. 每次构建前设置 PATH

Git Bash（推荐）：

```bash
export PATH="/c/123/_tools/bin:/c/123/_tools/msys64/msys64/mingw64/bin:/c/123/_tools/SDL2-2.30.9/x86_64-w64-mingw32/bin:$PATH"
cd /c/123/E-ink_screen_project
PYTHONIOENCODING=utf-8 ./.venv/Scripts/pio.exe run -e simulator
```

PowerShell：

```powershell
$env:PATH = "C:\123\_tools\bin;C:\123\_tools\msys64\msys64\mingw64\bin;C:\123\_tools\SDL2-2.30.9\x86_64-w64-mingw32\bin;$env:PATH"
$env:PYTHONIOENCODING = "utf-8"
cd C:\123\E-ink_screen_project
.\.venv\Scripts\pio.exe run -e simulator
```

产物：`.pio\build\simulator\program.exe`（约 31 MB）。
运行前 PATH 里必须同时有 MSYS2 的 `mingw64\bin`（`libstdc++-6.dll`/`libgcc_s_seh-1.dll`/`libwinpthread-1.dll`）和 SDL2 的 `bin`（`SDL2.dll`），否则会直接以错误码 127 退出。
运行（需要 PATH 中包含 SDL2 的 bin 目录，或把 `SDL2.dll` 复制到 exe 同目录）：

```bash
./.venv/Scripts/pio.exe run -e simulator -t run_simulator
```

## 3. 兼容层改了什么

1. **`scripts/patch_simulator_host.py`**（PlatformIO 预构建脚本，仅 `win32` 生效）
   对 `.pio/libdeps/<env>/simulator/` 中下载的 crosspoint-simulator 做幂等补丁：
   - `src/esp_random.h`：新增 `_WIN32` 分支，用 `BCryptGenRandom` 实现
     `esp_fill_random`（不包含 `windows.h`，避免 Win32 宏污染固件标识符）；
   - `src/MD5Builder.h`、`src/MD5Builder_linux.h`、`src/mbedtls/sha256.h`：
     把 `#elif defined(__linux__)` 扩为 `#elif defined(__linux__) || defined(_WIN32)`；
   - `run_simulator.py`：可执行文件路径在 Windows 上使用 `program.exe`。
2. **`scripts/simulator_compat/include/`**：Windows 下缺失的 POSIX 头文件垫片：
   - `openssl/md5.h`、`openssl/sha.h`（声明，实现在 `SimulatorWinCompat.c`）
   - `sys/socket.h`、`sys/select.h`、`arpa/inet.h`、`netinet/in.h` → 自包含的 POSIX socket 声明桩（不引入 `winsock2.h`/`windows.h`，避免 Win32 宏污染固件头文件；socket 调用返回失败，网络功能在 Windows 模拟器上暂不可用）
   - `sys/wait.h`（`WIFEXITED`/`WEXITSTATUS`）
   - `sys/statvfs.h`（模拟器只用来显示 SD 容量，返回固定值）
   - `simulator_win_prelude.h`：强制包含，声明 `strlcpy/strlcat/setenv/unsetenv/fsync/mkstemp`
3. **`src/platform/SimulatorWinCompat.c`**：上述函数的实现（MD5/SHA-1/SHA-256 及
   POSIX 小工具），只在 `SIMULATOR && _WIN32` 下编译，对硬件固件零影响。
4. **`platformio.ini`** 的 `[env:simulator]`：
   - 新增 Windows 条件 `build_flags`：
     `-include scripts/simulator_compat/include/simulator_win_prelude.h -Iscripts/simulator_compat/include -lws2_32 -lbcrypt`
   - 新增 `pre:scripts/patch_simulator_host.py`。

## 4. 已知限制 / 注意事项

- 这是本地 fork 的 Windows 适配，Linux/macOS 构建路径保持不变（补丁脚本在非 Windows 跳过）。
- 模拟器网络层（POSIX socket / `/tmp` 临时文件 / shell 调用 curl）尚未完整移植到
  Windows：UI、SD 卡模拟、书库、阅读、表盘、AirPage 的本地图片显示应可用；
  涉及 HTTP 拉取（OPDS、OTA、Web 服务器）的功能在 Windows 模拟器上可能不可用，
  必要时后续补丁。
- 当前 `freeink-sdk` 子模块停在 `240e699`（比 CrossMux 记录的 pin `c77ef90` 新），
  因为拉取时 GitHub 连接不稳定。网络恢复后执行：
  ```bash
  cd freeink-sdk
  git fetch --depth 1 origin c77ef90da4ffaa5e5ce35a238e572cc023260d5e
  git checkout c77ef90da4ffaa5e5ce35a238e572cc023260d5e
  ```
- 上游 `platformio.ini` 中 `simulator_*` 各设备 env 用 `extends = env:simulator`，
  会继承本文的 Windows 兼容标志与补丁脚本。

## 5. 自动化冒烟测试（截图 / 脚本按键）

模拟器库本身提供无交互测试入口（见 `.pio/libdeps/simulator/simulator/README.md`
的 *Automated QA and screenshots*）：

```bash
# 用独立目录当 SD 卡，启动后 1.2s 截图，2s 退出
mkdir -p /c/123/_tools/sim_shots /c/123/_tools/sim_sd
export PATH="/c/123/_tools/bin:/c/123/_tools/msys64/msys64/mingw64/bin:/c/123/_tools/SDL2-2.30.9/x86_64-w64-mingw32/bin:$PATH"
CROSSPOINT_SIM_SD="C:/123/_tools/sim_sd" \
CROSSPOINT_SIM_INPUT_SCRIPT="1200:SHOT:C:/123/_tools/sim_shots/home.bmp;2000:QUIT" \
./.pio/build/simulator/program.exe
```

- 按键脚本：`<毫秒>:<按键>[:按住毫秒]`，可选 `BACK/ENTER/LEFT/RIGHT/UP/DOWN/POWER/SLEEP/HOME/QUIT`；
  支持 `WAIT:<正则>`、`SHOT:<bmp 路径>`。
- `CROSSPOINT_SIM_SCREEN_TEXT=1` 会在每次刷新后把屏幕文字打印到日志，便于无显示环境检查。
- 截图是 BMP，可以直接用图片查看器打开确认界面。

> 上游 crosspoint-simulator 的 README 写明“Native Windows is not supported; use WSL”，
> 本文档描述的兼容层是本 fork 新增的本地支持；如果遇到非 UI 功能（网络/HTTP）异常，
> 优先在 Linux/WSL 下复核。
