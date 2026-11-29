# lvglConverter CLI 使用说明

`lvglConverter` 是一个命令行工具,把 **PNG 地图瓦片**转换成 LVGL 嵌入式显示使用的
二进制图像文件(`.bin`)。

---

## 2. 用法

```
lvglConverter <inputFolder> [options]
```

### 参数

| 参数 | 说明 |
| --- | --- |
| `<inputFolder>` | **必填**。包含「编号子文件夹」的根目录,里面存放 PNG 地图瓦片。 |

### 选项

| 选项 | 说明 |
| --- | --- |
| `--type <T>` | 目标像素格式:`RGB565SWAP`(默认)或 `RGB565`。`RGB332` / `RGB888` 为占位格式,不可用。 |
| `--output <dir>` | 把生成的 `.bin` 写入指定目录(而非源 PNG 同目录),**相对子文件夹结构保持不变**。`-o` 是其简写。 |
| `--ignore-existing` | 若某瓦片的 `.bin` 已存在且大小为规定长度(131076 字节),则跳过不重写。 |
| `-h`, `--help` | 打印帮助并退出。 |

* 额外支持（不影响原有行为）：`-help` 等价于 `--help`；`--type rgb565_swap` 是 `RGB565SWAP` 的下划线写法，等价于 `rgb565swap`。

> 参数顺序任意,例如 `--type RGB565SWAP "C:\tiles"` 也可以。

---

## 3. 输入目录结构(重要)

工具会**递归**收集 PNG,但只处理位于「数字命名子文件夹」下的瓦片:

```
tiles\
├── 0\            ← 数字文件夹,会被扫描
│   ├── 0.png
│   └── 1.png
├── 1\            ← 数字文件夹,会被扫描
│   └── 0.png
└── number\       ← 非数字文件夹,被忽略
    └── 0.png     ← 不会被转换
```

判定规则:子文件夹名称能解析为 **≥0 的整数** 才进入递归。因此 `0`、`1`、`42` 有效,
`number`、`layer`、`-1`(负数)无效。

---

## 4. 输出

* 默认情况下,每个被转换的 `.png` 会在**同目录**下生成一个同名 `.bin`。
* 使用 `--output <dir>`(或 `-o`)时,`.bin` 会写入该目录,**相对子文件夹结构保持不变**:
  输入 `tiles\0\0.png` 对应输出 `<dir>\0\0.bin`。父目录会自动创建。
* `.bin` 结构:`[ uint32 小端头信息 ][ RGB565 像素数据 ]`。
  * 头信息:把高×宽及标志位打包进一个 little-endian `uint`(含固定标志位)。
  * 每个像素为一个 `ushort` 的 5-6-5 打包值。
* `RGB565`:像素字节按小端写入;`RGB565SWAP`:按大端写入(高字节在前)。

---

## 5. 退出码

| 退出码 | 含义 |
| --- | --- |
| `0` | 所有瓦片全部转换成功。 |
| `1` | 部分失败(控制台会列出失败/未处理的文件)。 |
| `2` | 用法或参数错误(缺参数、未知选项、不可用格式等)。 |

在脚本中可用 `%EXITCODE%`(批处理)或 `$LASTEXITCODE`(PowerShell)判断结果。

---

## 6. 示例

```bash
# 基本转换(默认 RGB565SWAP)
lvglConverter "D:\map\tiles"

# RGB565SWAP 交换字节序
lvglConverter "D:\map\tiles" --type RGB565SWAP

# 跳过已生成且大小正确的 .bin(增量/断点续跑)
lvglConverter "D:\map\tiles" --ignore-existing

# 把 .bin 输出到指定目录,相对子文件夹结构保持不变
lvglConverter "D:\map\tiles" --output "D:\map\lvgl_bins"
# 等价简写: lvglConverter "D:\map\tiles" -o "D:\map\lvgl_bins"

# 组合用法
lvglConverter "D:\map\tiles" --type RGB565SWAP --ignore-existing
```

---



