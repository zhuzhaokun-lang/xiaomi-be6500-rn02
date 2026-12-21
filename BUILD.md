# 构建资料

[发布页](https://github.com/zhuzhaokun-lang/xiaomi-be6500-rn02/releases/tag/rn02-v3) 提供固件包和 `rn02-v3-source.tar.gz`。后者含 [ImmortalWrt 8cfdd7f](https://github.com/VIKINGYFY/immortalwrt/tree/8cfdd7fbf9c7d707152f40da328853c713bd357c)、[固定版本的 feeds](build/feed-revisions.txt) 和主要依赖的源代码归档。配套的设备树补丁、内核驱动源码、LuCI 文件及构建配置在本仓库的 [build](build/) 目录。下载缓存非完整离线镜像。

在 Ubuntu 上将源码归档解压至本仓库旁的空目录。下面的 `B` 指向本仓库的 build 目录，工作目录为解压后的 `src`。使用独立的普通用户和新的本地签名密钥。

```bash
patch -p1 < "$B/board.patch"
./scripts/feeds update -i
./scripts/feeds install -a
cp "$B/openwrt.config" .config
make defconfig
make -j4 download
make -j4 tools/install toolchain/install
make -j4 target/linux/prepare
K=build_dir/target-aarch64_cortex-a53_musl/linux-qualcommbe_ipq53xx/linux-6.18.67
test -d "$K/drivers" && cp -R "$B/linux/drivers/." "$K/drivers/"
make -j4
```

用同一树编译 `luci-i18n-base-zh-cn`、`luci-i18n-firewall-zh-cn`、`luci-i18n-package-manager-zh-cn`，只把这三个 APK 放入独立目录。先保存未额外安装中文包的 `root.squashfs`。在空目录调用 `bash "$B/pack.sh" /绝对路径/src /绝对路径/中文包目录`。内存镜像取自同次构建的 `*xiaomi_be6500-initramfs-uImage.itb`。构建时检查 [包清单](build/packages.txt) 和 [内核配置](build/kernel.config)，其中 `@TOPDIR@` 表示源码根目录。

自行编译的版本、签名和文件摘要可能不同，发布包的刷机工具只接受本次发布的固定摘要。完整源码重编译路径未从空目录全程复测。[分区配方](build/part23.ini) 使用 UBI 126976 字节逻辑块，系统卷上限 16252928 字节。

各组件沿用其上游授权及声明。源码包内含 COPYING 和 LICENSES。无线固件来自 [ath12k-firmware-ddwrt 774f0cc](https://github.com/VIKINGYFY/ath12k-firmware-ddwrt/tree/774f0ccab90cd587dd679e0c73c721f22fff8dc8)，见 [Qualcomm 声明](build/Qualcomm-Notice.txt)。本项目与小米、OpenWrt 及 ImmortalWrt 官方无隶属关系。
