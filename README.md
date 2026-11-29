# 地图瓦片下载器 (mapdl) — CLI 使用文档

`mapdl.exe` 是一个命令行地图瓦片（Tile）批量下载工具，内置高德地图数据源（中国 gcj02，子域 s=1–4）。可指定缩放级别、地理范围（边界框/预设区域）、并发线程，并在下载后按级别合并为整图。输出恒为 PNG。

- 语言/平台：C++17 / Windows
- 编译产物：`build\mapdl.exe`
- 依赖：自包含的 stb 图像库（PNG），运行时无第三方 DLL（构建需 MSYS2 GCC）

---

## 一、构建与安装

本项目通过 Makefile 使用 GCC（MSYS2 ucrt64）构建。**请在 MSYS2 ucrt64 终端中执行命令**——该终端已预置好 `g++`、`make`、`sh`，可直接编译，不会报「找不到 g++ / /bin/sh」错误。

打开方式：从 Windows 开始菜单启动 **MSYS2 ucrt64**（或 MSYS2 Launcher 里的 `ucrt64`），会自动进入带正确环境的路径。

```sh
cd /c/0_CODE/AMapDownload
make            # 生成 build\mapdl.exe
make clean      # 删除 build\ 目录
```

产物位于 `build\mapdl.exe`，可在同一终端中直接运行：

```sh
.\build\mapdl.exe help
```

> 若必须在普通 cmd / PowerShell 中构建或运行，需要先把 MSYS2 运行时加入 PATH（否则会出现「找不到 g++」「/bin/sh 不存在」或运行时报 `STATUS_DLL_NOT_FOUND`）：
>
> ```bat
> set "PATH=C:\msys64\ucrt64\bin;C:\msys64\usr\bin;%PATH%"
> C:\msys64\usr\bin\sh.exe -c "cd /c/0_CODE/AMapDownload && make"
> ```

### 常见报错处理

| 现象 | 原因 | 解决 |
| --- | --- | --- |
| `g++: command not found` / `make: command not found` | 未在 MSYS2 环境中执行 | 使用上面「MSYS2 ucrt64 终端」，或先 `set PATH=...` |
| `/bin/sh: No such file or directory` | Makefile 用 `/bin/sh`，普通 cmd/PowerShell 没有 | 在 MSYS2 ucrt64 终端中执行 `make` |
| 运行 `mapdl.exe` 报 `0xC0000135 / STATUS_DLL_NOT_FOUND` | 缺少 MSYS2 C++ 运行时 DLL | 把 `C:\msys64\ucrt64\bin` 加入 PATH，或在 MSYS2 终端内运行 |
| `make: *** [target] Error 1`（编译报错） | 编译器或头文件缺失 | 确认已用 MSYS2 ucrt64 终端并成功找到 `g++` |


---

## 二、命令总览

工具支持三个顶层命令：

| 命令 | 说明 |
| --- | --- |
| `download [options]` | 下载瓦片（默认命令） |
| `regions` | 列出预设可用区域名与范围 |
| `help` / `-h` / `--help` | 显示帮助 |

```bat
mapdl.exe help
mapdl.exe regions
mapdl.exe download --minz 12 --maxz 14 --bbox 120.5,30.2,121.0,30.8 --out tiles\hangzhou
```

> 不带任何参数运行会打印帮助信息并退出。

---

## 三、快速开始

### 1. 下载高德地图某区域瓦片（推荐）

```bat
mapdl.exe download \
  --minz 12 --maxz 14 \
  --bbox 120.5,30.2,121.0,30.8 \
  --out tiles\hangzhou
```

### 2. 用逗号列表指定缩放级别

```bat
mapdl.exe download --zooms 12,13,14 --bbox 120.5,30.2,121.0,30.8 --out tiles\hz
```

### 3. 按省/市名称下载（预设区域，自动填充经纬度边界框）

不必手填坐标，直接用预设区域名：

```bat
mapdl.exe download \
  --region 杭州 \
  --minz 12 --maxz 14 \
  --out tiles\hangzhou
```

- 预设覆盖全部省级行政区及主要城市（见 `src/region.cpp` 的枚举表）。
- 区域边界框为 gcj02，统一按 gcj02 处理。
- 运行 `mapdl.exe regions` 可列出全部可用区域名与范围。

### 4. 对已下载瓦片只做合并（不联网）

地图瓦片此前已下载完毕，现在只想按级别合并成整图时，用 `--no-download` 跳过下载阶段。必须提供与下载时**完全一致**的参数（缩放级别、`--bbox/--region`、`--pathstyle`、`--out`），否则合并读不到瓦片：

```bat
mapdl.exe download \
  --minz 13 --maxz 15 \
  --bbox 120.5,30.2,121.0,30.8 \
  --pathstyle 3 \
  --merge \
  --out tiles\hz_merged
```

- `--no-download` 会跳过下载阶段（不发起任何网络请求），直接对已存在瓦片执行合并。
- 合并产物位于 `<out>\tile-merge\z=<级别>.png`，按级别各生成一张整图。
- 若某级别尺寸宽或高超过 65535 像素，该级别合并会被自动跳过并打印提示。

---

## 四、选项详解（download）

| 选项 | 说明 | 默认值 |
| --- | --- | --- |
| `--zooms <10,11,12>` | 指定缩放级别，逗号分隔 | 与 `--minz/--maxz` 二选一 |
| `--minz <z> --maxz <z>` | 用范围表示缩放级别 | — |
| `--bbox a,b,c,d` | 边界框：最小经度,最小纬度,最大经度,最大纬度（gcj02 度数） | 必填 |
| `--region <名称>` | 预设省/市区域名，自动填充经纬度边界框（gcj02），用 `regions` 查看所有可用区域 | 与 `--bbox` 二选一 |
| `--out <dir>` | 瓦片保存目录 | `tiles` |
| `--pathstyle <0..3>` | 文件路径模板索引（见第五节） | `3` |
| `--proxy host:port` | HTTP 代理 | 直连 |
| `--threads <N>` | 并发线程数 | CPU 核数 |
| `--cover` | 覆盖已存在的瓦片 | 否 |
| `--no-download` | 跳过下载阶段，仅对已存在瓦片执行合并（需配合 `--merge`） | 否 |
| `--merge` | 下载后按级别合并为整图 | 否 |
| `--errortype <0\|1\|2>` | 错误处理：0=跳过,1=重试至成功,2=固定次数重试 | `1` |
| `--retrytimes <N>` | `errortype=2` 时的重试次数 | `5` |
| `-h`, `--help` | 显示帮助 | — |

> **必填项**：一次下载必须同时满足 —— ① `--zooms` 或 `--minz/--maxz`；② `--bbox` 或 `--region`。缺少任一都会报错退出（返回码 2）。数据源固定为高德地图，无需指定。

---

## 五、路径模板（pathstyle）

`--pathstyle` 决定瓦片文件的存储子目录结构，取值 0–3：

| 索引 | 模板 | 说明 |
| --- | --- | --- |
| `0` | `{z}/{x}/{y}` | 标准目录风格 |
| `1` | `{z}/{xy}` | xy 合并命名 |
| `2` | `{z}/{xz}{y}` | xz 拼接后接 y |
| `3` | `{z}/{x}/{y}` | 标准目录风格（默认） |

---

## 六、坐标系统说明

- 工具固定使用高德地图（中国 gcj02，子域 s=1–4），输入坐标统一按 `gcj02`（火星坐标系）处理。
- 工具会在内部把 gcj02 转换为 wgs84 后再计算墨卡托瓦片坐标，无需命令行指定坐标系。

---

## 七、格式与合并

- 输出恒为 PNG：单片与合并图均为 PNG。
- `--merge`：每下载完一个级别后自动调用合并逻辑，按级别生成整图。

---

## 八、错误处理与重试

| `--errortype` | 行为 |
| --- | --- |
| `0` | 跳过错误瓦片，继续后续任务 |
| `1` | 重试直至成功（默认） |
| `2` | 固定次数重试，次数由 `--retrytimes` 指定（默认 5） |

下载结束后会打印各级别成功/失败统计；若存在任何错误则返回码为 1，否则为 0。

---

## 九、注意事项与限制

1. **仅 Windows**：构建使用 MSYS2 GCC。
2. **图像格式**：输出恒为 PNG（自包含 stb 编码）。
3. **子域扩展**：高德数据源的子域 `{1-4}` 会自动展开为镜像域名（s=1..4）。
4. **目录创建**：`--out` 指定的保存目录会在运行时自动创建。
5. **网络代理**：通过 `--proxy host:port` 配置；不填则直连。
6. **返回码**：0=全部成功，1=存在错误瓦片，2=参数/坐标无效。

---

## 十、数据源

工具固定使用高德地图作为唯一数据源（中国 gcj02 坐标系，子域 s=1–4），无需通过命令行选择或传入自定义 URL。
