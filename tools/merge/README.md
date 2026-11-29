# 地图瓦片合并整图工具 (mapdl-merge)

独立的命令行工具，把**已经下载好的**高德地图瓦片按缩放级别（zoom）合并成完整的 PNG 整图。

它与顶层的下载器 `mapdl.exe` 是两个相互独立的项目：下载器负责下载瓦片，本工具只负责合并，互不混合。

## 依赖

- Windows + MSYS2/MinGW toolchain（`g++`，支持 C++17）
- 共享源码：`../../src/` 下的 `geo.cpp`、`http.cpp`、`img.cpp`、`json.cpp`、`merge.cpp`、`regiondb.cpp`、`task.cpp`、`url.cpp`
- 区域配置：`../../regiondb/regions.conf`（运行目录需能访问到该文件）

## 编译

```bash
cd merge
make            # 产出 build/mapdl-merge.exe
make clean      # 清理 build/
```

Makefile 会把 `../../src/` 下的共享源码与本项目的 `main.cpp` 链接为单个可执行文件 `build/mapdl-merge.exe`。

## 用法

工具本身即合并功能，无需子命令前缀，直接带选项调用：

```
mapdl-merge.exe [options]
```

### 选项

| 选项 | 说明 |
|---|---|
| `--in <dir>` | 已下载瓦片目录（需含 `z/x/y.png`），默认 `./tiles` |
| `--out <dir>` | 合并整图输出目录，默认 `<in>/tile-merge` |
| `--minz <z>` `--maxz <z>` | 要合并的缩放级别范围（必需） |
| `--bbox a,b,c,d` | 边界框：最小经度,最小纬度,最大经度,最大纬度（gcj02 度数） |
| `--region <name>` | 区域名（省/市/区县，支持中文名或 adcode），读取 `regiondb/regions.conf` |
| `--threads <N>` | 并发线程数（默认 CPU 核数） |
| `-h`, `--help` | 显示帮助 |

`--region` 与 `--bbox` 二选一：用 `--region` 会自动从配置里查边界；否则必须显式提供 `--bbox`。

## 示例

```bash
# 用区域名（昆山），合并 12~14 级，输出到 tiles/kunshan/tile-merge/
mapdl-merge.exe --in tiles/kunshan --region 昆山市 --minz 12 --maxz 14

# 显式指定边界框，并自定义输出目录
mapdl-merge.exe --in ./tiles --out ./merged \
    --bbox 120.867,31.151,121.114,31.489 --minz 12 --maxz 14
```

## 输出

- 每个级别生成一张 PNG：`<out>/tile-merge/z=<z>.png`（例如 `z=12.png`）。
- 瓦片基于**高德 gcj02 网格**计算覆盖范围；边界各会多包含部分被区域多边形穿过的瓦片，属正常现象。
- 示例尺寸（昆山市）：z12 = 1024x1280、z13 = 1792x2560、z14 = 3328x4864。

## 与下载器的关系

- 下载器 `mapdl.exe`（顶层 Makefile）：下载瓦片，可选 `--merge` 在下载后直接合并。
- 本工具 `mapdl-merge.exe`：只读已有瓦片、只做合并，不联网、不下载。适合瓦片已下好、想重新合成整图的场景。

两者复用同一套合并逻辑（`task::calcLayerInst` / `task::mergeLayer` + `MergeEngine`），坐标基准一致。
