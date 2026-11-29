# 编译说明与踩坑记录

本项目使用 `Makefile` 构建，目标为 `build/mapdl.exe`。
在 Windows 上必须通过 MSYS2 的 bash shell 编译，不能直接用原生 Windows 的 `make`。

## 正确的编译方式

```bash
C:\msys64\usr\bin\bash.exe -c 'export PATH="/ucrt64/bin:/mingw64/bin:/usr/bin:$PATH"; cd /c/0_CODE/AMapDownload; make clean && make'
```

前置条件：已安装 gcc 工具链（`pacman -S mingw-w64-ucrt-x86_64-gcc`）。

## 编译过程中踩过的坑

1. **原生 Windows `make` 无法运行此 Makefile**
   Makefile 通过 `SHELL := /bin/sh` 使用 Unix 命令（`rm -rf build`、`mkdir -p`）。
   原生 `make.exe` 找不到 Windows 上不存在的 `rm`，直接报
   “系统指定的途径不存在 / CreateProcess(...) failed”。必须改用 MSYS2 bash。

2. **g++ 不在 PATH 中**
   gcc 包 `mingw-w64-ucrt-x86_64-gcc` 安装到 `/ucrt64/bin/`（不是 `/mingw64/bin/`）。
   不加 `/ucrt64/bin` 到 PATH 时，`g++` 无法解析。

3. **gcc 工具链其实没装好**
   `/mingw64/bin` 是空的，`which g++` 无结果。本地 pacman 缓存里有包
   （`/var/cache/pacman/pkg/mingw-w64-ucrt-x86_64-gcc-16.2.0-7-any.pkg.tar.zst`），
   用 `pacman -S mingw-w64-ucrt-x86_64-gcc` 重装后即可得到 `/ucrt64/bin/g++.exe`。

4. **bash `-l` 登录 shell 会切换工作目录**
   使用 `bash -lc '...'` 会从 `/home/admin` 启动，导致 make 找不到 Makefile
   （“没有规则可制作目标 clean / 找不到 makefile”）。必须在命令里显式 `cd` 到项目目录，
   并用 `bash -c`（不带 `-l`）。

5. **仅有警告，无错误**
   `-Wall` 下会输出：geo.cpp/task.cpp 的未使用变量、http.cpp 的未使用标签、
   以及对 `#pragma comment(lib, "ws2_32.lib")` 的 “ignoring pragma”（该语法仅 MSVC 有效）。
   均为无害警告，可忽略。

## 提交与推送时的坑（git push via SSH）

6. **MSYS bash 里 HOME 被设为 /home/admin，导致 git 的 ssh 找不到密钥**
   `~/.ssh`（/home/admin/.ssh）是空的，真正的私钥与 known_hosts 在 Windows 的
   `C:\Users\admin\.ssh`。git 调用的 ssh 按 `$HOME/.ssh` 查找，于是：
   - 首次 push 报 “Host key verification failed”（known_hosts 为空）；
   - 改用 `-o UserKnownHostsFile=/home/admin/.ssh/...` 又写不进去且找不到私钥，
     报 “Permission denied (publickey)”。
   解决：显式指定真实路径推送。
   ```bash
   export GIT_SSH_COMMAND="ssh -i /c/Users/admin/.ssh/id_ed25519 \
     -o UserKnownHostsFile=/c/Users/admin/.ssh/known_hosts \
     -o StrictHostKeyChecking=yes"
   git push origin master
   ```
