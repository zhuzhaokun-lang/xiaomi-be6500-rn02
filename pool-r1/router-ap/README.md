# 路由/AP

在 Linux 构建环境中，先用上层脚本生成干净的 R1 底包。在本目录将环境变量 `rd` 设为包含 `dist/files/rn02-pool.squashfs` 的绝对路径，运行 `bash build.sh`。脚本会校验底包，添加菜单、权限和服务，并检查生成的 `rn02-ap.squashfs`。用它替换构建目录中的 `dist/files/rn02-pool.squashfs`，再用上层 `pack-upgrade.py` 重新打包并更新校验清单。运行 `node ui.cjs` 可测试菜单与交互。

这是构建资料。请勿将单个文件直接刷入分区。
