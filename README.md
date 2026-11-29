# 地图瓦片下载器 (mapdl) — CLI 使用文档

`mapdl.exe` 是一个命令行地图瓦片（Tile）批量下载工具，内置高德地图数据源（中国 gcj02，子域 s=1–4）。可指定缩放级别、地理范围（边界框/预设区域）、并发线程，并在下载后按级别合并为整图。输出恒为 PNG。

- 语言/平台：C++17 / Windows
- 编译产物：`build\mapdl.exe`
- 依赖：自包含的 stb 图像库（PNG），运行时无第三方 DLL（构建需 MSYS2 GCC）

### 项目组成

本项目现在包含**两个相互独立的命令行工具**，下载与合并职责分离：

| 工具 | 可执行文件 | 用途 | 文档 |
| --- | --- | --- | --- |
| 下载器 `mapdl` | `build\mapdl.exe` | 批量下载高德瓦片；可选在下载后按级别合并为整图 | 本文档 |
| 合并器 `mapdl-merge` | `tools\merge\build\mapdl-merge.exe` | 只把已下载的瓦片按级别合成为 PNG 整图（不联网、不下载） | [合并工具文档](tools/merge/README.md) |

若只想对已下载瓦片做合并，请使用子项目 `tools/merge/` 下的 `mapdl-merge.exe`（见上方链接），无需走下载流程。两者复用同一套合并逻辑与 gcj02 坐标基准。

---

## 一、构建

在 **MSYS2 ucrt64** 终端中执行：

```sh
cd /c/0_CODE/AMapDownload
make
```

产物为 `build\mapdl.exe`。

```sh
make clean      # 删除 build\ 目录
```

### 构建合并工具（独立项目）

合并工具 `mapdl-merge.exe` 位于子项目 `tools/merge/`，用其自带的 Makefile 单独编译：

```sh
cd tools/merge
make            # 产出 build\mapdl-merge.exe
make clean      # 删除 tools\merge\build\ 目录
```

---

## 二、命令总览

`mapdl.exe` 是**纯下载工具**，顶层仅支持 `download` 一个命令（以及帮助标志）：

| 命令 | 说明 |
| --- | --- |
| `download [options]` | 下载瓦片（默认命令，可选 `--merge` 在下载后合并为整图） |
| `-h` / `--help` | 显示帮助（返回码 0） |

```bat
mapdl.exe --help
mapdl.exe download --minz 12 --maxz 14 --bbox 120.5,30.2,121.0,30.8 --out tiles\hangzhou
```

> 不带任何参数运行会打印帮助信息并退出（返回码 0）。
>
> 若只想做合并、不走下载，见独立工具 [mapdl-merge.exe](tools/merge/README.md)，它没有 `download` 命令，直接带选项调用即可。

---

## 三、快速开始

### 1. 下载高德地图某区域瓦片（推荐）

```bat
mapdl.exe download \
  --minz 12 --maxz 14 \
  --bbox 120.5,30.2,121.0,30.8 \
  --out tiles\hangzhou
```

### 2. 按省/市名称下载（读本地 regions.conf）

不必手填坐标，直接用区域名。工具从 `regiondb/regions.conf` 预置的省/市/区县边界中查找，取其矩形框（gcj02）并用于下载：

```bat
mapdl.exe download \
  --region 杭州 \
  --minz 12 --maxz 14 \
  --out tiles\hangzhou
```

- 区域名支持中文或拼音（如 `杭州` / `hangzhou`），两者等价，也支持 adcode。
- 边界框为 gcj02，统一按 gcj02 处理。
- 配置来自 `regiondb/regions.conf`；若未找到该区域会直接报错并退出（返回码 2）。

### 3. 对已下载瓦片只做合并（不联网）

地图瓦片此前已下载完毕，现在只想按级别合并成整图时，用 `--no-download` 跳过下载阶段。必须提供与下载时**完全一致**的参数（缩放级别、`--bbox/--region`、`--out`），否则合并读不到瓦片：

```bat
mapdl.exe download \
  --minz 13 --maxz 15 \
  --bbox 120.5,30.2,121.0,30.8 \
  --merge \
  --out tiles\hz_merged
```

- `--no-download` 会跳过下载阶段（不发起任何网络请求），直接对已存在瓦片执行合并。
- 合并产物位于 `<out>\tile-merge\z=<级别>.png`，按级别各生成一张整图。
- 若某级别尺寸宽或高超过 65535 像素，该级别合并会被自动跳过并打印提示。

> **独立的合并工具**：如果不想把合并绑在下载命令里，可用子项目 `tools/merge/` 的 `mapdl-merge.exe`（见 [合并工具文档](tools/merge/README.md)）。它只读 `<in>` 目录的瓦片、按级别合成为 `<out>/tile-merge/z=<级别>.png`，用法更简洁。

---

## 四、选项详解（download）

| 选项 | 说明 | 默认值 |
| --- | --- | --- |
| `--minz <z> --maxz <z>` | 指定缩放级别（范围） | — |
| `--bbox a,b,c,d` | 边界框：最小经度,最小纬度,最大经度,最大纬度（gcj02 度数） | 必填 |
| `--region <名称>` | 区域名（省/市，支持中文名或拼音），从 `regiondb/regions.conf` 读取精确边界框（gcj02） | 与 `--bbox` 二选一 |
| `--out <dir>` | 瓦片保存目录 | `tiles` |
| `--proxy host:port` | HTTP 代理 | 直连 |
| `--threads <N>` | 并发线程数 | CPU 核数 |
| `--cover` | 覆盖已存在的瓦片 | 否 |
| `--no-download` | 跳过下载阶段，仅对已存在瓦片执行合并（需配合 `--merge`） | 否 |
| `--merge` | 下载后按级别合并为整图 | 否 |
| `--errortype <0\|1\|2>` | 错误处理：0=跳过,1=重试至成功,2=固定次数重试 | `1` |
| `--retrytimes <N>` | `errortype=2` 时的重试次数 | `5` |
| `-h`, `--help` | 显示帮助 | — |

> **必填项**：一次下载必须同时满足 —— ① `--minz/--maxz`；② `--bbox` 或 `--region`。缺少任一都会报错退出（返回码 2）。数据源固定为高德地图，无需指定。

---

## 五、瓦片存储结构

瓦片统一按 `{z}/{x}/{y}` 结构保存（例如 `14/13647/6717.png`），无可选路径模板。

---

## 六、坐标系统说明

- 工具固定使用高德地图（中国 gcj02，子域 s=1–4），输入坐标统一按 `gcj02`（火星坐标系）处理。
- 若你的坐标是原始 GPS / WGS84 数据，需先转换为 gcj02 再传入，否则瓦片会整体偏移。

---

## 七、错误处理与重试

| `--errortype` | 行为 |
| --- | --- |
| `0` | 跳过错误瓦片，继续后续任务 |
| `1` | 重试直至成功（默认） |
| `2` | 固定次数重试，次数由 `--retrytimes` 指定（默认 5） |

下载结束后会打印各级别成功/失败统计；若存在任何错误则返回码为 1，否则为 0。

---

## 八、注意事项与限制

1. **仅 Windows**：构建使用 MSYS2 GCC。
2. **图像格式**：输出恒为 PNG（自包含 stb 编码）。
3. **子域扩展**：高德数据源的子域 `{1-4}` 会自动展开为镜像域名（s=1..4）。
4. **目录创建**：`--out` 指定的保存目录会在运行时自动创建。
5. **网络代理**：通过 `--proxy host:port` 配置；不填则直连。
6. **返回码**：0=全部成功，1=存在错误瓦片，2=参数/坐标无效。

---

## 九、数据源

工具固定使用高德地图作为唯一数据源（中国 gcj02 坐标系，子域 s=1–4），无需通过命令行选择或传入自定义 URL。

---

## 十、性能表现

实测下载速度（千兆网络环境）：

| 指标 | 实测值 |
| --- | --- |
| 并发速率 | 约 5,000 片/秒 |
| 数据吞吐 | 约 44 MB/s（≈350 Mbps） |
| 平均单片大小 | 约 8.8 KB（PNG） |

- 默认并发线程数等于 CPU 核数，核心越多越快；可用 `--threads <N>` 手动调整。
- 实际速度受高德服务器响应、网络质量与下载区域影响，上表为参考值。
