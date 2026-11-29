# lvglConverter CLI 使用说明

`lvglConverter` 是一个命令行工具,把 **PNG 地图瓦片**转换成 LVGL 嵌入式显示使用的
二进制图像文件(`.bin`)。

---

## 2. 用法

```
lvglConverter <inputFolder> [options]
```

### 参数与选项

| 参数 / 选项 | 说明 |
| --- | --- |
| `<inputFolder>` | **必填**。包含「编号子文件夹」的根目录,里面存放 PNG 地图瓦片。 |
| `--output <dir>` | 把生成的 `.bin` 写入指定目录(而非源 PNG 同目录),**相对子文件夹结构保持不变**。`-o` 是其简写。 |
| `--ignore-existing` | 若某瓦片的 `.bin` 已存在且大小为规定长度(131076 字节),则跳过不重写。 |
| `-h`, `--help` | 打印帮助并退出。 |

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
# 基本转换(输出固定为 RGB565SWAP)
lvglConverter "D:\map\tiles"

# 跳过已生成且大小正确的 .bin(增量/断点续跑)
lvglConverter "D:\map\tiles" --ignore-existing

# 把 .bin 输出到指定目录,相对子文件夹结构保持不变
lvglConverter "D:\map\tiles" --output "D:\map\lvgl_bins"
# 等价简写: lvglConverter "D:\map\tiles" -o "D:\map\lvgl_bins"

# 组合用法:跳过已生成瓦片 + 输出到指定目录
lvglConverter "D:\map\tiles" --ignore-existing --output "D:\map\lvgl_bins"
```

---



