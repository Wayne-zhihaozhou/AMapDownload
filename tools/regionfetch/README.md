# 高德区域信息获取工具 (rf)

独立的高德行政区边界获取 CLI，与地图瓦片下载器 `mapdl` 分离。用于先一次性从高德拉取全部省/市/区县边界并完整保存到磁盘，再离线把该文件转换成下载器可使用的 `mapdl_regions.json`。

## 快速开始

整个流程分三步：**构建 → 拉取 → 转换**。所有命令都在本目录（`tools/regionfetch/`）下执行。

```bash
# 1. 编译出 rf.exe（首次需要，之后无需重复）
make

# 2. 获取高德 Web服务 API Key（见下方「获取 API Key」），然后拉取全国边界数据
rf.exe fetch amap_region_raw.json --key <YOUR_KEY> --throttle 0.2

# 3. 把完整数据转换成下载器配置，输出到上层 tools/mapdl_regions.json
rf.exe convert amap_region_raw.json ..\mapdl_regions.json
```

完成后，`tools/mapdl_regions.json` 即可被 `mapdl` 直接使用。之后如需重新生成该配置文件，只需重复第 3 步（离线、可反复执行），无需再次联网拉取。

> 路径说明：`fetch` 生成的 `amap_region_raw.json` 保存在本目录；`convert` 读取本地该文件，把下载器配置输出到上层 `tools/mapdl_regions.json`（供 `mapdl` 使用）。

## 前置条件

- **编译环境**：Windows + g++（支持 C++17）。通过 Makefile 构建，见下方「构建」。
- **高德 Web服务 API Key**：本工具调用高德「Web服务」接口，必须使用 **Web服务** 类型的 Key（在控制台创建时选择「Web服务」类别；JS 密钥不可用）。获取步骤：

  1. **注册并登录**：前往 [高德开放平台](https://lbs.amap.com/)，打开[控制台](https://console.amap.com)，注册一个开发者账号并完成实名认证。
  2. **创建应用**：进入「应用管理」，点击「创建新应用」，随意填写名称与类型即可。
  3. **添加 Key**：在该应用下点击「添加 Key」，名称随意填写。创建时若让你选密钥类型，请选择 **「Web服务」**。
  4. 复制生成的 Key，用于下面的 `fetch` 命令（`--key <KEY>`）。

> 免费额度：Web服务接口约 **150000 次/天** 的免费调用配额，足够一次性拉取全国省/市/区县数据。超出或限额用尽会返回错误并退出，不会部分写入。

## 构建

```bash
make            # 生成 build/rf.exe
make clean      # 删除编译产物
```

构建命令等价于：`g++ -std=c++17 -Wall -O2 -Isrc -c src/*.cpp` 后链接 `-lws2_32`。

## 命令详解

```
rf.exe fetch <outfile> --key <KEY> [--throttle <sec>]
rf.exe convert <infile> <mapdl_regions.json>
rf.exe help
```

### fetch

从高德 `districts` 接口逐层拉取省、市、区县边界，完整保存为 JSON（含每个区域的名称 `name`、行政区代码 `adcode`、区号 `citycode`、级别 `level`、中心点 `center`、矩形框 `bbox` 与多边形坐标 `polyline`）。网络请求较重，建议只运行一次。

- `--key <KEY>`：高德 Web服务 API Key（必需）
- `--throttle <sec>`：每次请求间隔秒数（默认 0）

示例：

```
rf.exe fetch amap_region_raw.json --key <YOUR_KEY> --throttle 0.2
```

### convert

读取 fetch 生成的完整文件，提取省/市/区县的矩形框，生成 `mapdl` 的 `regiondb::load` 可消费的 `mapdl_regions.json`（仅保留 name/adcode/bbox，不含 polyline/citycode/level/center）。可脱离网络反复执行。

示例：

```
rf.exe convert amap_region_raw.json ..\mapdl_regions.json
```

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

## 注意事项

- `fetch` 只应运行一次：全国省/市/区县数据量较大，联网拉取耗时且消耗配额。
- `amap_region_raw.json` 是中间产物，体积较大；`mapdl_regions.json` 才是下载器真正需要的配置，可反复用 `convert` 重新生成。
- 若 `fetch` 返回错误并退出（未写入文件），通常是 Key 类型不对或额度用尽，请检查后重试。
