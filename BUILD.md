# 编译教程

本项目用 `Makefile` + MSYS2 GCC 构建，产物为 Windows 可执行文件。所有编译操作都必须在 **MSYS2** 的 bash shell 中完成，不能直接用原生 Windows 的 `make`。

## 环境要求

- 系统：Windows
- 工具链：MSYS2（ucrt64），已安装 gcc
  ```bash
  pacman -S mingw-w64-ucrt-x86_64-gcc
  ```
- `make`：MSYS2 自带的 GNU Make

## 编译下载器 mapdl

在 MSYS2 bash 中执行（关键：把 `/ucrt64/bin` 加入 PATH，让 `g++` 可被解析）：

```sh
export PATH="/ucrt64/bin:/mingw64/bin:/usr/bin:$PATH"
cd /c/0_CODE/AMapDownload
make clean      # 删除 build\ 目录
make            # 产出 build\mapdl.exe
```

产物为 `build\mapdl.exe`。编译过程可能出现若干警告（未使用变量、未使用标签、对 MSVC 专属 `#pragma comment` 的 “ignoring pragma”），均为无害警告，可忽略。

## 编译合并工具 mapdl-merge

合并工具是独立子项目 `tools/merge/`，用其自带的 Makefile 单独编译：

```sh
export PATH="/ucrt64/bin:/mingw64/bin:/usr/bin:$PATH"
cd tools/merge
make            # 产出 build\mapdl-merge.exe
make clean      # 删除 tools\merge\build\ 目录
```

## 常见问题

1. **原生 Windows `make` 跑不了此 Makefile**
   Makefile 通过 `SHELL := /bin/sh` 调用 Unix 命令（`rm -rf build`、`mkdir -p`），而 Windows 上没有 `rm`，原生 make 会报 “CreateProcess(...) failed”。必须进 MSYS2 bash。

2. **`g++` 不在 PATH**
   gcc 安装到 `/ucrt64/bin/`（不是 `/mingw64/bin/`）。不加 `/ucrt64/bin` 到 PATH 时 `g++` 无法解析。

3. **gcc 工具链未装好**
   `/mingw64/bin` 为空、`which g++` 无结果时，说明 gcc 没装上。本地 pacman 缓存有包时用 `pacman -S mingw-w64-ucrt-x86_64-gcc` 安装/重装即可得到 `/ucrt64/bin/g++.exe`。

4. **`bash -lc` 登录 shell 会切换工作目录**
   用 `bash -lc '...'` 会从 `/home/admin` 启动，导致 make 找不到 Makefile（“没有规则可制作目标”）。必须在命令里显式 `cd` 到项目目录，并用 `bash -c`（不带 `-l`）。

5. **git push via SSH 时 ssh 找不到密钥**
   MSYS bash 的 `HOME=/home/admin`，其 `.ssh` 为空；真正的私钥与 known_hosts 在 Windows 的 `C:\Users\admin\.ssh`。git 调用的 ssh 按 `$HOME/.ssh` 查找，会报 “Host key verification failed” 或 “Permission denied (publickey)”。显式指定真实路径即可：
   ```bash
   export GIT_SSH_COMMAND="ssh -i /c/Users/admin/.ssh/id_ed25519 \
     -o UserKnownHostsFile=/c/Users/admin/.ssh/known_hosts \
     -o StrictHostKeyChecking=yes"
   git push origin master
   ```
