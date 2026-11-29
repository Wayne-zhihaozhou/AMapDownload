## 一、快速开始

### 1. 下载某区域瓦片

```bat
mapdl.exe download \
  --minz 12 --maxz 14 \
  --bbox 120.5,30.2,121.0,30.8 \
  --out tiles\hangzhou
```

### 2. 按省/市名称下载（读 `mapdl_regions.json`）

不必手填坐标，直接用区域名。工具从 `mapdl_regions.json` 预置的边界中查找矩形框（gcj02）并用于下载：

```bat
mapdl.exe download \
  --region 杭州 \
  --minz 12 --maxz 14 \
  --out tiles\hangzhou
```

- 区域名支持中文或拼音（`杭州` / `hangzhou`），等价，也支持 adcode。
- 边界框为 gcj02，统一按 gcj02 处理。
- 配置来自 `mapdl_regions.json`；未找到该区域会直接报错并退出（返回码 2）。

### 3. 对已下载瓦片只做合并（不联网）

```bat
mapdl.exe download \
  --minz 13 --maxz 15 \
  --bbox 120.5,30.2,121.0,30.8 \
  --no-download --merge \
  --out tiles\hz_merged
```

- `--no-download` 跳过下载阶段（不发起任何网络请求），必须同时带 `--merge`。
- 参数（缩放级别、`--bbox/--region`、`--out`）须与下载时**完全一致**，否则读不到瓦片。
- 产物位于 `<out>\tile-merge\z=<级别>.png`；某级别尺寸超 65535 像素会自动跳过并提示。

> **独立的合并工具**：不想把合并绑在下载命令里，可用子项目 `tools/merge/` 的 `mapdl-merge.exe`（见 [合并工具文档](tools/merge/README.md)）。它只读 `<in>` 目录瓦片、按级别合成为 `<out>/tile-merge/z=<级别>.png`。

---

## 二、选项详解（download）

顶层仅支持 `download` 一个命令及帮助标志；不带任何参数运行会打印帮助并退出（返回码 0）。

| 选项 | 说明 | 默认值 |
| --- | --- | --- |
| `--minz <z> --maxz <z>` | 指定缩放级别（范围） | — |
| `--bbox a,b,c,d` | 边界框：最小经度,最小纬度,最大经度,最大纬度（gcj02 度数） | 必填 |
| `--region <名称>` | 区域名（省/市，支持中文名或拼音），从 `mapdl_regions.json` 读取精确边界框（gcj02） | 与 `--bbox` 二选一 |
| `--out <dir>` | 瓦片保存目录 | `tiles` |
| `--proxy host:port` | HTTP 代理 | 直连 |
| `--threads <N>` | 并发线程数 | 自动（CPU核数×4，限制在 16~96） |
| `--cover` | 覆盖已存在的瓦片 | 否 |
| `--no-download` | 跳过下载阶段，仅对已存在瓦片执行合并（需配合 `--merge`） | 否 |
| `--merge` | 下载后按级别合并为整图 | 否 |
| `--errortype <0\|1\|2>` | 错误处理：0=跳过,1=重试至成功,2=固定次数重试 | `1` |
| `--retrytimes <N>` | `errortype=2` 时的重试次数 | `5` |
| `-h`, `--help` | 显示帮助 | — |

> **必填项**：一次下载须同时满足 —— ① `--minz/--maxz`；② `--bbox` 或 `--region`。缺少 `--minz/--maxz` 返回码 1；缺 `--bbox`/`--region` 或区域名在配置中不存在则返回码 2。数据源固定为高德，无需指定。

---

## 三、坐标系统说明

工具固定使用高德地图（中国 gcj02，子域 webrd01–webrd04）。输入坐标统一按 `gcj02`（火星坐标系）处理；若你的坐标是原始 GPS / WGS84 数据，需先转换为 gcj02 再传入，否则瓦片会整体偏移。

---

## 四、注意事项与限制

1. **仅 Windows**：构建使用 MSYS2 GCC。
2. **图像格式**：输出恒为 PNG（自包含 stb 编码）。
3. **子域扩展**：数据源主机名字段 `webrd0{1-4}` 会自动展开为 webrd01–webrd04。
4. **目录创建**：`--out` 指定的保存目录会在运行时自动创建。
5. **网络代理**：通过 `--proxy host:port` 配置；不填则直连。
6. **返回码**：0=全部成功，1=存在错误瓦片，2=参数/坐标无效。

---

## 五、性能表现

实测下载速度（千兆网络环境）：

| 指标 | 实测值 |
| --- | --- |
| 并发速率 | 约 5,000 片/秒 |
| 数据吞吐 | 约 44 MB/s（≈350 Mbps） |
| 平均单片大小 | 约 8.8 KB（PNG） |

默认并发线程数为 CPU 核数×4（限制在 16~96），可用 `--threads <N>` 手动调整；实际速度受高德服务器响应、网络质量与下载区域影响，上表为参考值。
