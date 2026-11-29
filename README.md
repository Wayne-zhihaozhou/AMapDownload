# 地图瓦片下载器 (mapdl) — CLI 使用文档

`mapdl.exe` 是一个命令行地图瓦片（Tile）批量下载工具，支持内置图层与自定义 URL 模板，可指定缩放级别、地理范围（边界框/多边形）、并发线程、输出格式，并在下载后按级别合并为整图。

- 语言/平台：C++17 / Windows (MSVC `cl.exe`)
- 编译产物：`build\mapdl.exe`
- 依赖：GDI+（Windows 系统图像库，随系统提供），无第三方依赖

---

## 一、构建与安装

使用 Makefile 通过 MSVC 编译器构建：

```bat
make            # 或: nmake，生成 build\mapdl.exe
make clean      # 删除 build\ 目录
```

构建需要 `cl.exe`（Visual Studio / Windows SDK 的开发者命令行环境）。产物位于 `build\mapdl.exe`。可将该文件加入 PATH 或直接调用：

```bat
.\build\mapdl.exe help
```

---

## 二、命令总览

工具支持三个顶层命令：

| 命令 | 说明 |
| --- | --- |
| `download [options]` | 下载瓦片（默认命令） |
| `list` | 列出内置可用图层 |
| `help` / `-h` / `--help` | 显示帮助 |

```bat
mapdl.exe help
mapdl.exe list
mapdl.exe download --provider amap ...
```

> 不带任何参数运行会打印帮助信息并退出。

---

## 三、快速开始

### 1. 下载高德地图某区域瓦片（推荐）

```bat
mapdl.exe download \
  --provider amap \
  --minz 12 --maxz 14 \
  --bbox 120.5,30.2,121.0,30.8 \
  --out tiles\hangzhou
```

### 2. 用逗号列表指定缩放级别

```bat
mapdl.exe download --provider amap --zooms 12,13,14 --bbox 120.5,30.2,121.0,30.8 --out tiles\hz
```

### 3. 自定义图层 URL（任意瓦片服务）

```bat
mapdl.exe download \
  --url "https://tile.example.com/{z}/{x}/{y}.png" \
  --zooms 10-14 \
  --bbox 120.0,30.0,121.0,31.0 \
  --out tiles\custom
```

### 4. 多边形区域下载 + JPG 格式 + 合并整图

```bat
mapdl.exe download \
  --provider amap \
  --poly 120.5,30.2;121.0,30.2;121.0,30.8;120.5,30.8 \
  --minz 13 --maxz 15 \
  --format jpg \
  --merge \
  --out tiles\hz_merged
```

### 6. 按省/市名称下载（预设区域，自动填充经纬度边界框）

不必手填坐标，直接用预设区域名：

```bat
mapdl.exe download \
  --provider amap \
  --region 杭州 \
  --minz 12 --maxz 14 \
  --out tiles\hangzhou
```

- 预设覆盖全部省级行政区及主要城市（见 `src/region.cpp` 的枚举表）。
- 区域边界框为 gcj02，默认按 gcj02 处理；若需其他坐标系用 `--coord` 显式指定。
- 运行 `mapdl.exe regions` 可列出全部可用区域名与范围。

### 5. 对已下载瓦片只做合并（不联网）

地图瓦片此前已下载完毕，现在只想按级别合并成整图时，用 `--no-download` 跳过下载阶段。必须提供与下载时**完全一致**的参数（`--provider/--url`、缩放级别、`--bbox/--poly/--region`、`--pathstyle`、`--out`），否则合并读不到瓦片：

```bat
mapdl.exe download \
  --provider amap \
  --minz 13 --maxz 15 \
  --bbox 120.5,30.2,121.0,30.8 \
  --pathstyle 3 \
  --merge \
  --out tiles\hz_merged
```

- `--no-download` 会跳过下载阶段（不发起任何网络请求），直接对已存在瓦片执行合并。
- 合并产物位于 `<out>\tile-merge\z=<级别>.<png|jpg>`，按级别各生成一张整图。
- 若某级别尺寸宽或高超过 65535 像素，该级别合并会被自动跳过并打印提示。

---

## 四、选项详解（download）

| 选项 | 说明 | 默认值 |
| --- | --- | --- |
| `--provider <name>` | 内置图层名（用 `list` 查看），或与 `--url` 一起使用 | — |
| `--url <template>` | 自定义瓦片 URL 模板，含 `{z}/{x}/{y}` 与 `{a-z}/{1-9}` 子域占位符 | — |
| `--name <name>` | 图层名（影响 Bing/Tencent 等方言 URL） | `Custom` |
| `--zooms <10,11,12>` | 指定缩放级别，逗号分隔 | 与 `--minz/--maxz` 二选一 |
| `--minz <z> --maxz <z>` | 用范围表示缩放级别 | — |
| `--bbox a,b,c,d` | 边界框：最小经度,最小纬度,最大经度,最大纬度（WGS84 度数） | 必填 |
| `--poly lng,lat;lng,lat...` | 多边形顶点（逗号或分号分隔），自动闭合 | 与 `--bbox` 二选一 |
| `--region <名称>` | 预设省/市区域名，自动填充经纬度边界框（gcj02），用 `regions` 查看所有可用区域 | 与 `--bbox/--poly` 二选一 |
| `--out <dir>` | 瓦片保存目录 | `tiles` |
| `--format png\|jpg` | 输出格式（同时决定单片与合并格式；GDI+ 支持 PNG/JPEG/BMP） | `png` |
| `--pathstyle <0..3>` | 文件路径模板索引（见第五节） | `3` |
| `--coord wgs84\|gcj02` | 输入坐标系统 | `wgs84` |
| `--proxy host:port` | HTTP 代理 | 直连 |
| `--threads <N>` | 并发线程数 | CPU 核数 |
| `--jpgquality <0..1>` | JPG 质量 | `0.9` |
| `--cover` | 覆盖已存在的瓦片 | 否 |
| `--no-download` | 跳过下载阶段，仅对已存在瓦片执行合并（需配合 `--merge`） | 否 |
| `--merge` | 下载后按级别合并为整图 | 否 |
| `--errortype <0\|1\|2>` | 错误处理：0=跳过,1=重试至成功,2=固定次数重试 | `1` |
| `--retrytimes <N>` | `errortype=2` 时的重试次数 | `5` |
| `-h`, `--help` | 显示帮助 | — |

> **必填项**：一次下载必须同时满足 —— ① `--provider` 或 `--url`；② `--zooms` 或 `--minz/--maxz`；③ `--bbox`、`--poly` 或 `--region`。缺少任一都会报错退出（返回码 2）。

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

- **输入**：通过 `--coord` 指定你提供的 `--bbox` / `--poly` 坐标所属系统，默认 `wgs84`（WGS84/GPS）。
- 若数据来自国内地图（如高德），通常属于 `gcj02`（火星坐标系），请使用 `--coord gcj02`。工具会在内部把 gcj02 转换为 wgs84 后再计算墨卡托瓦片坐标。
- 内置图层 `amap`（高德）本身基于中国 gcj02 数据，子域为 s=1–4；传入其 bbox/poly 时按实际坐标系用 `--coord` 声明即可。

---

## 七、格式与合并

- `--format png`：单片与合并图均为 PNG（默认）。
- `--format jpg`：单片保存为 JPG，合并整图也输出 JPG；可用 `--jpgquality` 控制质量（0–1，默认 0.9）。
- 图像后端为 GDI+，现成支持 PNG / JPEG / BMP；无需任何第三方库。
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

1. **仅 Windows + MSVC**：Makefile 使用 `cl.exe`，需在开发者命令行环境下构建。
2. **图像格式**：GDI+ 现成支持 PNG / JPEG / BMP。
3. **子域扩展**：URL 模板中的 `{a-z}` / `{1-9}` 会被自动展开为镜像域名（如 `{1-4}` → s=1..4）。
4. **目录创建**：`--out` 指定的保存目录会在运行时自动创建。
5. **网络代理**：通过 `--proxy host:port` 配置；不填则直连。
6. **返回码**：0=全部成功，1=存在错误瓦片，2=参数/坐标无效。

---

## 十、内置图层

运行 `mapdl.exe list` 查看当前可用图层（可通过源码 `src\provider.cpp` 扩展）：

```
可用图层:
  高德地图 / amap : 高德地图(中国.gcj02,子域s=1-4)
```
