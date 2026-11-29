# 高德区域边界获取工具（rf）使用说明

## 这个工具是干什么的

`rf` 是一个独立的命令行小工具，专门用来从高德地图获取全国省、市、区县的行政边界信息。它跟地图瓦片下载器 `mapdl` 是两个分开的工具，各干各的活。

整个使用流程分两步：

1. **联网拉取一次**：从高德接口把所有省、市、区县的边界数据完整下载下来，存成一个 JSON 文件。
2. **离线转换多次**：把上一步的文件转换成下载器 `mapdl` 能用的 `amap-region-simplified.json`。这一步不需要联网，可以反复执行。

---

## 第一步：申请高德 API Key

这个工具用的是高德的「Web服务」接口，所以 Key 必须是 **Web服务** 类型。如果你建的是 JS 密钥，是用不了的。

申请步骤：

1. **注册登录**：打开 [高德开放平台](https://lbs.amap.com/)，进入[控制台](https://console.amap.com)，注册开发者账号并完成实名认证。
2. **创建应用**：在「应用管理」里点「创建新应用」，名字和类型随便填。
3. **添加 Key**：在这个应用下点「添加 Key」，名字随便填。**关键是类型要选「Web服务」**。
4. **复制 Key**：生成后复制这串 Key，后面 `fetch` 和 `convert` 命令要用（参数是 `--key <KEY>`）。

> **免费额度**：Web服务接口每天大约有 **150000 次** 免费调用，拉一遍全国数据绰绰有余。如果额度用完或出错，程序会直接报错退出，不会只写一半文件。

---

## 命令一览

```
tile-region-fetch.exe help [-h | --help]
tile-region-fetch.exe fetch <outfile> --key <KEY> [--throttle <sec>]
tile-region-fetch.exe convert <infile> <outfile>
```

一共就三个命令：`help`、`fetch`、`convert`。

---

## help：看帮助

打印用法说明。`help`、`-h`、`--help` 三种写法都行。

---

## fetch：联网拉取边界数据

从高德的 `districts` 接口一层层往下拉：省 → 市 → 区县。拉到的每个区域都会完整保存，包括：

- 名称 `name`
- 行政区代码 `adcode`
- 区号 `citycode`
- 级别 `level`
- 中心点 `center`
- 矩形框 `bbox`
- 多边形坐标 `polyline`

因为要发很多网络请求，**建议只运行一次**，把数据存好。

**参数说明：**

| 参数 | 是否必需 | 说明 |
|---|---|---|
| `<outfile>` | 是（位置参数） | 输出的完整 JSON 文件路径，比如 `amap-region-raw.json` |
| `--key <KEY>` | 是 | 高德 **Web服务** 类型的 API Key（JS 密钥不行） |
| `--throttle <sec>` | 否 | 每次请求之间等几秒，默认 `0`（不等待） |

**示例：**

```
tile-region-fetch.exe fetch amap-region-raw.json --key <YOUR_KEY> --throttle 0.2
```

---

## convert：离线转换成下载器配置

读取 `fetch` 生成的那个完整文件，只提取省/市/区县的矩形框，生成 `mapdl` 的 `regiondb::load` 能用的 `amap-region-simplified.json`。

输出文件**只保留三个字段**：`name`、`adcode`、`bbox`。`polyline`、`citycode`、`level`、`center` 这些都不保留。

这一步不联网，可以反复执行。

**参数说明：**

| 参数 | 是否必需 | 说明 |
|---|---|---|
| `<infile>` | 是 | `fetch` 生成的完整 JSON，比如 `amap-region-raw.json` |
| `<outfile>` | 是 | 下载器配置的输出路径，比如 `..\amap-region-simplified.json` |

**示例：**

```
tile-region-fetch.exe convert amap-region-raw.json ..\amap-region-simplified.json
```

---

## 退出码

| 码 | 含义 |
|---|---|
| `0` | 成功 |
| `1` | 运行失败（拉取/转换出错、文件读写失败等） |
| `2` | 参数错误（缺必需参数或用错命令） |

**几个注意点：**

- `--key` 和 `--throttle` 只对 `fetch` 有效，传给 `convert` 会被忽略。
- 两个命令都**不支持**一次传多个文件，也不支持通配符。

---

## 输出文件里都有什么

### fetch 产出的完整文件

每个区域节点包含这些字段（省、市、区县、街道逐层嵌套）：

| 字段 | 类型 | 作用 |
|---|---|---|
| `name` | string | 区域名称，如 "北京市"、"怀柔区"。用于按名字找区域 |
| `adcode` | string | 国家标准行政区代码（6位）。区域的唯一标识，查下级时用它当关键字 |
| `citycode` | string | 长途电话区号，如 "010"。只有市/区县/街道节点有，省节点没有 |
| `level` | string | 行政级别：`province`（省）/`city`（市）/`district`（区县）/`street`（街道） |
| `center` | object `{lng,lat}` | 区域中心点经纬度（gcj02）。`lng` 是经度，`lat` 是纬度，用于定位和投影计算 |
| `bbox` | object `{minlng,minlat,maxlng,maxlat}` | 区域边界的矩形框（最小/最大经纬度）。由 center/polyline/子级中心点推导出来，是下载器划分瓦片范围的实际依据 |
| `polyline` | string | 区域边界的多边形坐标串，格式 `"经度,纬度;经度,纬度;..."`。只有顶层省节点有完整边界，用来校验 bbox |
| `cities` / `districts` | array | 子级行政区列表：`cities` 下面是市，`districts` 下面是区县/街道。递归下去就是省→市→区县→街道的树 |

> **注意**：`bbox` 不是高德直接返回的，而是程序根据上面的坐标信息推算出来的矩形近似。其他字段都是高德原样返回、原样保存的。

### convert 产出的下载配置（给 mapdl 用）

只保留下载器需要的三个字段，结构同样是省→市→区县树：

| 字段 | 类型 | 作用 |
|---|---|---|
| `name` | string | 区域名称，供 `--region <名称>` 按名字查找 |
| `adcode` | string | 行政区代码，供 `--region <adcode>` 按代码查找 |
| `bbox` | object `{minlng,minlat,maxlng,maxlat}` | 边界矩形框，下载器据此算各级别瓦片的覆盖范围 |

---

## 典型使用流程

1. 先跑一次 `fetch`，把完整边界数据存到当前目录的 `amap-region-raw.json`。
2. 以后需要更新下载器配置时，反复跑 `convert`，读取本地的 `amap-region-raw.json`，生成或更新上层目录的 `..\amap-region-simplified.json`。

简单说就是：**联网拉一次，离线转多次**。
