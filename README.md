# 高德地图瓦片下载器 (amap-download)

`amap-download` 是一个命令行工具，按缩放级别从高德地图批量下载地理瓦片（PNG）。支持按坐标框或区域名（省/市）指定范围、并发下载、HTTP 代理与错误重试；数据源固定为高德，统一使用 gcj02（火星坐标系）。

## 1、性能表现

实测下载速度（千兆网络环境）：

| 指标 | 实测值 |
| --- | --- |
| 并发速率 | 约 5,000 片/秒 |
| 数据吞吐 | 约 44 MB/s（≈350 Mbps） |
| 平均单片大小 | 约 8.8 KB（PNG） |

默认并发线程数为 CPU 核数×4（限制在 16~96），可用 `--threads <N>` 手动调整；实际速度受高德服务器响应、网络质量与下载区域影响，上表为参考值。

---

## 2、快速开始

### 1. 下载某区域瓦片

```bat
amap-download.exe download \
  --minz 12 --maxz 14 \
  --bbox 120.5,30.2,121.0,30.8 \
  --out tiles\hangzhou
```

### 2. 按省/市名称下载（读 `amap-region-simplified.json`）

不必手填坐标，直接用区域名。工具从 `amap-region-simplified.json` 预置的边界中查找矩形框（gcj02）并用于下载：

```bat
amap-download.exe download \
  --region 杭州 \
  --minz 12 --maxz 14 \
  --out tiles\hangzhou
```

- 区域名支持中文或拼音（`杭州` / `hangzhou`），等价，也支持 adcode。
- 边界框为 gcj02，统一按 gcj02 处理。
- 配置来自 `amap-region-simplified.json`；未找到该区域会直接报错并退出（返回码 2）。

---

## 3、选项详解（download）

顶层仅支持 `download` 一个命令及帮助标志；不带任何参数运行会打印帮助并退出（返回码 0）。

| 选项 | 说明 | 默认值 |
| --- | --- | --- |
| `--minz <z> --maxz <z>` | 指定缩放级别（范围） | — |
| `--bbox a,b,c,d` | 边界框：最小经度,最小纬度,最大经度,最大纬度（gcj02 度数） | 必填 |
| `--region <名称>` | 区域名（省/市，支持中文名或拼音），从 `amap-region-simplified.json` 读取精确边界框（gcj02） | 与 `--bbox` 二选一 |
| `--out <dir>` | 瓦片保存目录 | `tiles` |
| `--proxy host:port` | HTTP 代理 | 直连 |
| `--threads <N>` | 并发线程数 | 自动（CPU核数×4，限制在 16~96） |
| `--cover` | 覆盖已存在的瓦片 | 否 |
| `--errortype <0\|1\|2>` | 错误处理：0=跳过,1=重试至成功,2=固定次数重试 | `1` |
| `--retrytimes <N>` | `errortype=2` 时的重试次数 | `5` |
| `-h`, `--help` | 显示帮助 | — |

> **必填项**：一次下载须同时满足 —— ① `--minz/--maxz`；② `--bbox` 或 `--region`。缺少 `--minz/--maxz` 返回码 1；缺 `--bbox`/`--region` 或区域名在配置中不存在则返回码 2。数据源固定为高德，无需指定。

---

## 4、坐标系统说明

工具固定使用高德地图（中国 gcj02，子域 webrd01–webrd04）。输入坐标统一按 `gcj02`（火星坐标系）处理；若你的坐标是原始 GPS / WGS84 数据，需先转换为 gcj02 再传入，否则瓦片会整体偏移。

## 5、配套工具 (tools/)

`tools/` 下是三个独立的辅助命令行工具，各自独立编译、互不依赖：

1. `tile-region-fetch` — 从高德接口拉取全国省/市/区县行政边界，离线转换成下载器用的 `amap-region-simplified.json`。
2. `tile-merge` — 把已下载好的瓦片按缩放级别合并成完整的 PNG 整图，只读已有瓦片、不联网。
3. `tiles-to-lvgl` — 把 PNG 地图瓦片转换成 LVGL 嵌入式显示使用的二进制图像文件（`.bin`）。


