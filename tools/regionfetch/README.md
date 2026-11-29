# 高德区域信息获取工具 (rf)

独立的高德行政区边界获取 CLI，与地图瓦片下载器 `mapdl` 分离。用于先一次性从高德拉取全部省/市/区县边界并完整保存到磁盘，再离线把该文件转换成下载器可使用的 `mapdl_regions.json`。

## 如何获取 API Key

本工具调用高德「Web服务」接口，必须使用 **Web服务** 类型的 Key（在控制台创建时选择「Web服务」类别；JS 密钥不可用）。获取步骤：

1. **注册并登录**：前往 [高德开放平台](https://lbs.amap.com/)，打开[控制台](https://console.amap.com)，注册一个开发者账号并完成实名认证。
2. **创建应用**：进入「应用管理」，点击「创建新应用」，随意填写名称与类型即可。
3. **添加 Key**：在该应用下点击「添加 Key」，名称随意填写。创建时若让你选密钥类型，请选择 **「Web服务」**。
4. 复制生成的 Key，用于下面的 `fetch` / `convert` 命令（`--key <KEY>`）。

> 免费额度：Web服务接口约 **150000 次/天** 的免费调用配额，足够一次性拉取全国省/市/区县数据。超出或限额用尽会返回错误并退出，不会部分写入。

## 用法

```
rf.exe help [-h | --help]
rf.exe fetch <outfile> --key <KEY> [--throttle <sec>]
rf.exe convert <infile> <outfile>
```

> 下列示例路径均相对于 rf 项目目录（`tools/regionfetch/`）。完整文件 `amap_region_raw.json` 由 `fetch` 在本目录生成；`convert` 读取本地该文件，把下载器配置输出到上层的 `..\mapdl_regions.json`（供 `mapdl` 使用）。

### help

打印用法说明。可用 `help`、`-h` 或 `--help`。

### fetch

从高德 `districts` 接口逐层拉取省、市、区县边界，完整保存为 JSON（含每个区域的名称 `name`、行政区代码 `adcode`、区号 `citycode`、级别 `level`、中心点 `center`、矩形框 `bbox` 与多边形坐标 `polyline`）。网络请求较重，建议只运行一次。

| 参数 | 是否必需 | 说明 |
|---|---|---|
| `<outfile>` | 是（位置参数） | 完整 JSON 输出文件路径，如 `amap_region_raw.json` |
| `--key <KEY>` | 是 | 高德 **Web服务** 类型 API Key（JS 密钥不可用） |
| `--throttle <sec>` | 否 | 每次请求间隔秒数，默认 `0`（不延迟） |

示例：

```
rf.exe fetch amap_region_raw.json --key <YOUR_KEY> --throttle 0.2
```

### convert

读取 fetch 生成的完整文件，提取省/市/区县的矩形框，生成 `mapdl` 的 `regiondb::load` 可消费的 `mapdl_regions.json`（仅保留 name/adcode/bbox，不含 polyline/citycode/level/center）。可脱离网络反复执行。

| 参数 | 是否必需 | 说明 |
|---|---|---|
| `<infile>` | 是 | `fetch` 生成的完整 JSON，如 `amap_region_raw.json` |
| `<outfile>` | 是 | 下载器配置输出路径，如 `..\mapdl_regions.json` |

示例：

```
rf.exe convert amap_region_raw.json ..\mapdl_regions.json
```

## 退出码

| 码 | 含义 |
|---|---|
| `0` | 成功 |
| `1` | 运行时失败（拉取/转换出错、文件读写失败等） |
| `2` | 参数错误（缺必需参数或用法不正确） |

> 说明：`--key` / `--throttle` 仅被 `fetch` 识别，传给 `convert` 会被忽略；两个命令均不支持同时传多个文件或通配符。

## 输出文件字段说明

### 完整文件（`fetch` 产出）

每个区域节点包含以下字段（省、市、区县、街道逐层嵌套）：

| 字段 | 类型 | 作用 |
|---|---|---|
| `name` | string | 区域名称，如 "北京市"、"怀柔区"。用于按名字定位区域 |
| `adcode` | string | 国家标准行政区代码（6位）。区域的唯一标识，查询下级时用它作为关键字 |
| `citycode` | string | 长途电话区号，如 "010"。仅市/区县/街道节点返回，省节点无此字段 |
| `level` | string | 行政级别："province"(省)/"city"(市)/"district"(区县)/"street"(街道)。标识该节点的层级 |
| `center` | object `{lng,lat}` | 区域中心点的经纬度（gcj02）。`lng` 为经度、`lat` 为纬度，用于定位与投影计算 |
| `bbox` | object `{minlng,minlat,maxlng,maxlat}` | 区域边界矩形框（最小/最大经纬度）。由 center/polyline/子级中心点推导得出，是下载器划分瓦片范围的实际依据 |
| `polyline` | string | 区域边界的多边形坐标串，格式 "经度,纬度;经度,纬度;..."。仅顶层省节点返回完整边界；用于校验 bbox |
| `cities` / `districts` | array | 子级行政区列表：`cities` 下接市，`districts` 下接区县/街道。递归构成省→市→区县→街道的树 |

> `bbox` 不是高德直接返回的字段，而是由上述坐标信息推导出的矩形近似；其余字段均为高德原始返回、原样保存。

### 下载配置（`convert` 产出，供 `mapdl` 使用）

仅保留下载器需要的三个字段，结构同为省→市→区县树：

| 字段 | 类型 | 作用 |
|---|---|---|
| `name` | string | 区域名称，供 `--region <名称>` 按名字查找 |
| `adcode` | string | 行政区代码，供 `--region <adcode>` 按代码查找 |
| `bbox` | object `{minlng,minlat,maxlng,maxlat}` | 边界矩形框，下载器据此计算各级别瓦片覆盖范围 |

## 典型流程

1. 运行一次 `fetch` 把完整边界数据落到本目录的 `amap_region_raw.json`。
2. 需要时多次 `convert` 读取本地 `amap_region_raw.json`、生成/更新上层 `..\mapdl_regions.json` 下载器配置。
