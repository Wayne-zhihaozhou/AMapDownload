# 高德区域信息获取工具 (rf)

独立的高德行政区边界获取 CLI,与地图瓦片下载器 `mapdl` 分离。用于先一次性从高德拉取全部省/市/区县边界并完整保存到磁盘,再离线把该文件转换成下载器可使用的 `regions.conf`。

## 构建

```
make
```

产出 `build/rf.exe`。

## 用法

```
rf.exe fetch <outfile> --key <KEY> [--throttle <sec>]
rf.exe convert <infile> <regions.conf>
rf.exe help
```

### fetch

从高德 `districts` 接口逐层拉取省、市、区县边界,完整保存为 JSON(含每个区域的名称 `name`、行政区代码 `adcode`、中心点 `center`、矩形框 `bbox` 与多边形坐标 `polyline`)。网络请求较重,建议只运行一次。

- `--key <KEY>`:高德 Web服务 API Key(必需)
- `--throttle <sec>`:每次请求间隔秒数(默认 0)

示例:

```
rf.exe fetch data\region_full.json --key <YOUR_KEY> --throttle 0.2
```

### convert

读取 fetch 生成的完整文件,提取省/市/区县的矩形框,生成 `mapdl` 的 `regiondb::load` 可消费的 `regions.conf`(仅保留 name/adcode/bbox,不含 polyline)。可脱离网络反复执行。

示例:

```
rf.exe convert data\region_full.json data\regions.conf
```

## 典型流程

1. 运行一次 `fetch` 把完整边界数据落到磁盘文件。
2. 需要时多次 `convert` 生成/更新下载器配置 `data/regions.conf`。
