# C++ 命名规范汇总表（基于 Core Guidelines / STL 风格）

## 1. 文件与目录命名
| 实体 | 推荐规范 | 正确示例 | 错误/避免示例 | 说明与依据 |
| :--- | :--- | :--- | :--- | :--- |
| **源文件** | 全小写 + 下划线 | `my_useful_class.cpp` | `MyUsefulClass.cpp` | 保持跨平台（Windows/Linux）兼容性。 |
| **头文件** | 全小写 + 下划线 | `my_useful_class.h` | `myUsefulClass.h`, `my.h` | 扩展名推荐 `.h` 和 `.cpp`（或 `.cc`，团队统一即可）。 |
| **目录名** | 全小写 + 下划线 | `network_utils/` | `NetworkUtils/` | 避免大小写混淆。 |

## 2. 类型命名（类、结构体、枚举、别名）
| 实体 | 推荐规范 | 正确示例 | 错误/避免示例 | 说明与依据 |
| :--- | :--- | :--- | :--- | :--- |
| **类 / 结构体** | `snake_case` | `class thread_pool`<br>`struct node_data` | `class ThreadPool`<br>`struct NodeData` | 与 C++ 标准库保持高度一致（如 `std::string`）。 |
| **枚举类型** | `snake_case` | `enum class error_code` | `enum class ErrorCode` | 同上。 |
| **枚举值** | `snake_case` | `error_code::file_not_found` | `error_code::FileNotFound` | 避免全大写，以防与宏冲突（Core Guidelines ES.9）。 |
| **类型别名** | `snake_case` | `using size_type = size_t;`<br>`using string_list = std::vector<std::string>;` | `using SizeType = ...`<br>`using StringList = ...` | 当别名作为类型使用时，全小写即可，避免使用 `_t` 后缀（POSIX 保留）。 |
| **模板类型参数** | `PascalCase` 或单大写字母 | `template<typename T>`<br>`template<typename Iterator>` | `template<typename t>` | 单字母大写或首字母大写的单词，以区别于普通变量。 |
| **概念 (Concepts)** | `snake_case` | `template<sortable T>` | `template<Sortable T>` | C++20 标准库惯例（如 `std::integral`）。 |

## 3. 函数与方法命名
| 实体 | 推荐规范 | 正确示例 | 错误/避免示例 | 说明与依据 |
| :--- | :--- | :--- | :--- | :--- |
| **普通函数** | `snake_case` | `void open_file();`<br>`int calculate_sum();` | `void OpenFile();`<br>`int calculateSum();` | 基于祈使动词，描述函数"做什么"。 |
| **成员函数** | `snake_case` | `void push_back();` | `void PushBack();` | 同普通函数。 |
| **获取器 (Getter)** | 与成员变量同名 | `int size() const;` | `int get_size() const;` | 直接去掉成员变量的前缀/后缀（如 `size_` 变成 `size()`）。 |
| **设置器 (Setter)** | `set_` + 变量名 | `void set_size(int size);` | `void Size(int size);` | 统一前缀。若返回引用支持链式调用，可返回 `*this`。 |
| **布尔函数** | `is_` / `has_` / `can_` | `bool is_empty() const;`<br>`bool has_value() const;` | `bool empty() const;` | 清晰的语义前缀，`empty()` 这种标准库特例除外。 |

## 4. 变量命名
| 实体 | 推荐规范 | 正确示例 | 错误/避免示例 | 说明与依据 |
| :--- | :--- | :--- | :--- | :--- |
| **局部变量** | `snake_case` | `int max_count = 0;` | `int maxCount;` | 保持简短但具描述性。 |
| **函数参数** | `snake_case` | `void draw(int x, int y);` | `void draw(int X, int Y);` | 同局部变量。 |
| **类成员变量** | `snake_case_` | `int buffer_size_;` | `int m_bufferSize;`<br>`int bufferSize;` | **强烈推荐加尾下划线**。可以一眼区分成员变量和局部变量/参数。 |
| **结构体成员** | `snake_case` | `struct point { int x; int y; };` | `struct point { int x_; int y_; };` | 纯数据聚合的结构体（POD），可不加后缀。 |
| **全局变量** | `g_` + `snake_case` | `g_system_clock;` | `system_clock;` | Core Guidelines 建议尽量避免全局变量。必须用时，加 `g_` 前缀。 |
| **静态变量** | `s_` + `snake_case` | `static int s_instance_count;` | `instance_count;` | 明确静态生命周期。 |

## 5. 常量与宏
| 实体 | 推荐规范 | 正确示例 | 错误/避免示例 | 说明与依据 |
| :--- | :--- | :--- | :--- | :--- |
| **常量/常量表达式** | `snake_case` | `constexpr int max_size = 1024;`<br>`const double pi = 3.14159;` | `MAX_SIZE`<br>`kMaxSize`<br>`Pi` | 依据 **ES.9**：**避免全大写**，以防与宏发生冲突。也不需要像 Google 风格那样加 `k` 前缀。 |
| **宏定义** | 全大写 + 下划线 | `#define MAX_BUFFER_SIZE 1024` | `#define max_buffer_size 1024` | **尽量避免使用宏**。若必须使用，全大写以警示开发者这是危险区域。 |

## 6. 命名空间与模板
| 实体 | 推荐规范 | 正确示例 | 错误/避免示例 | 说明与依据 |
| :--- | :--- | :--- | :--- | :--- |
| **命名空间** | 全小写 + 下划线 | `namespace my_project::network` | `namespace MyProject` | C++17 支持嵌套命名空间。 |
| **非类型模板参数** | `snake_case` | `template<int max_elements>` | `template<int MAX_ELEMENTS>` | 视作普通常量/变量处理。 |

---

## 💡 团队落地建议（核心细则）

1. **消除歧义**：表中最关键的约定是 **类成员变量加尾下划线 (`size_`)** 以及 **常量使用 `snake_case` 且不加任何前缀 (`max_size`)**。这能解决 C++ 开发中 90% 的命名冲突问题。
2. **不要混用**：如果选择了 Core Guidelines，就彻底放弃 `kMaxSize`（Google 风格）和 `m_maxSize`（匈牙利/微软风格）。
3. **CI 自动化强制**：使用 `clang-tidy` 的 `readability-identifier-naming` 检查，并在 `.clang-tidy` 文件中写好配置。文档写得再好，不如代码提交时自动报错有效。

### `.clang-tidy` 配置示例（直接复制使用）
```yaml
Checks: '-*,readability-identifier-naming'
CheckOptions:
  - key:             readability-identifier-naming.ClassCase
    value:           lower_case
  - key:             readability-identifier-naming.StructCase
    value:           lower_case
  - key:             readability-identifier-naming.FunctionCase
    value:           lower_case
  - key:             readability-identifier-naming.VariableCase
    value:           lower_case
  - key:             readability-identifier-naming.PrivateMemberSuffix
    value:           '_'
  - key:             readability-identifier-naming.EnumConstantCase
    value:           lower_case
  - key:             readability-identifier-naming.ConstantCase
    value:           lower_case
  - key:             readability-identifier-naming.NamespaceCase
    value:           lower_case
  - key:             readability-identifier-naming.MacroDefinitionCase
    value:           UPPER_CASE
```
