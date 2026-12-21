先使用GitHub 开源项目 kortin99/miwifi-ssh-unlock 专门针对 RN02 1.0.64 适配了该漏洞：打开SSH, 再拆机TTL打断UBOOT,刷入固件,  以下全部由AI处理完成, 使用原厂UBOOT及1.0.64硬件驱动,  如有人能利用kexec或其他改成不拆机就方便很多,   机器TTL测量出来电压了1.8V  我用的3.3V没烧坏, 提前买个1.8V          分布目的让更加中国人有信息自由,

# 第 1 步 · 原厂首刷

**仅限 RN02、原厂 1.0.64、128 MiB NAND、原厂 U-Boot 且稳定从槽 0 启动。** 有坏块、条件不符或已扩容，请停止。

> **原厂 SSH 不能直接刷 R1。** 首刷仍需 TTL 和网线。样机分阶段安装，完整流程仅做过离线校验。
>
> 首刷清空设置并删除原厂备用系统，Reset 无法恢复小米系统。先准备救援方案。任何一步报错都要停下，保持供电和串口连接。

## 1 · 准备电脑和串口

- 断电接 TTL，先核实[主板电平](https://ubuntu.com/hardware/docs/boards/how-to/special_hardware/uart-console/)。此样机为 **1.8 V**，勿直接用 3.3 V 或 5 V 发送。只接 GND、TX ↔ RX、RX ↔ TX，**不接 VCC**。串口设为 115200、8N1、无流控。
- 在 Linux 电脑解压 [R1 固件包](https://github.com/zhuzhaokun-lang/xiaomi-be6500-rn02/releases/download/rn02-r1/rn02-r1-firmware.zip)，进入 `01-first`。执行 `node verify.cjs`（Node.js 24）或 `(cd images && sha256sum -c SHA256SUMS)`，全部通过才继续。
- 拔掉 WAN，网线直连第 2 口。电脑设为 `192.168.31.100/24`，TFTP 根目录只放 `images/rn02-tx-ram.itb` 的副本，改名为 `initramfs.itb`。

## 2 · 串口启动内存系统

上电时按空格，看到 `IPQ5332#` 后逐行执行。

```text
printenv bootcmd flag_boot_rootfs flag_last_success flag_boot_success flag_ota_reboot autostart
```

应为 `bootmiwifi` 和 `0 0 1 0`，`autostart` 未设置或关闭。否则停止。不要执行 `saveenv`，原厂引导可能自动更新启动计数。

```text
setenv ipaddr 192.168.31.1
setenv serverip 192.168.31.100
tftpboot 0x55000000 initramfs.itb
crc32 0x55000000 0x1cc47a8
```

必须显示 **30164904 字节**和 **1736461c**，否则停止。

```text
setenv mtdparts
setenv bootargs 'console=ttyMSM0,115200n8'
bootm 0x55000000
```

进入 Linux 后按回车。仅试用可在此断电退出，**不要把 RAM 镜像写进闪存**。要继续安装，请在串口运行 `passwd` 设置临时密码。下节 SSH 连接的是这个内存系统。换系统时，先在串口核实 SSH 主机指纹。

## 3 · 电脑备份和写入

在隔离网络中，从电脑的 `01-first` 目录逐段执行。确保磁盘空间足够。备份含私密数据，只留在本地，不能当刷机包使用。

```sh
R=root@192.168.31.1
ssh "$R" 'mkdir -p /tmp/rn02/backup'
scp -O check.sh stage.sh "$R":/tmp/rn02/
ssh "$R" 'sh /tmp/rn02/check.sh'
```

看到 `RN02 RAM layout OK` 再备份。期间不要重启。

```sh
sh backup.sh ../rn02-backup
```

看到 `Backup hashes verified` 再传校验值和固件。

```sh
scp -O ../rn02-backup/mtd*.sha256 "$R":/tmp/rn02/backup/
scp -O images/rn02-split-mtd*.ubi "$R":/tmp/rn02/
ssh "$R" 'sh /tmp/rn02/stage.sh prepare'
```

看到 `OK prepare` 后，先写 mtd23（清空小米数据）。

```sh
ssh "$R" 'sh /tmp/rn02/stage.sh erase-23'
```

仅在出现 `OK erase-23` 后写 mtd19（替换主系统）。两步之间绝不能断电。

```sh
ssh "$R" 'sh /tmp/rn02/stage.sh erase-19'
```

出现 `OK erase-19` 后执行 `ssh "$R" 'sync && reboot'`，不要打断倒计时。初始化完成后用 `root` 登录 [LuCI](http://192.168.31.1/)，密码留空。立即设置管理和双频 Wi-Fi 密码，暂不装插件。

## 4 · 确认启动并初始化插件区

先检查后台、有线和无线。断电重启，确认能自动启动。在串口核实新系统的 SSH 指纹后，在电脑执行以下命令。

```sh
ssh "$R" 'sh -s' < verify-boot.sh > slot0-check.txt && tail -n 1 slot0-check.txt > slot0-ok
cat slot0-ok
```

只有最后一行显示 `RN02 slot 0 and ROM OK` 才继续。**下一步会永久清除 mtd20 的小米备用系统。** 再按本页第 2 节进入 RAM，设置临时密码。保留首次备份，再备份当前 mtd20。

```sh
ssh "$R" 'mkdir -p /tmp/rn02/backup'
scp -O check.sh stage.sh slot0-ok "$R":/tmp/rn02/
ssh "$R" 'sh /tmp/rn02/check.sh'
sh backup.sh ../rn02-before-plugins refresh20
scp -O ../rn02-before-plugins/mtd20.sha256 "$R":/tmp/rn02/backup/
ssh "$R" 'sh /tmp/rn02/stage.sh erase-backup-slot-20'
```

出现 `OK erase-backup-slot-20` 后执行 `ssh "$R" 'sync && reboot'`。正常启动后执行 `ssh "$R" 'sh -s -- full' < verify-boot.sh`。

看到 **`RN02 plugin mounts OK`** 后，继续[第 2 步 · 免 TTL 升级到 R1](POOL.md)。不要重复首刷。

<details>
<summary>分区与停机条件</summary>

| 分区 | 偏移（字节） | 容量 | 卷与用途 |
|---|---:|---:|---|
| mtd19 rootfs | 17039360 | 42 MiB | kernel · 50 LEB，rootfs_data · 262 LEB |
| mtd23 overlay | 106168320 | 26.75 MiB | rn02_rom · 128 LEB，cfg · 62 LEB，供 /www 使用 |
| mtd20 rootfs_1 | 61079552 | 42 MiB | rn02_plugins · 312 LEB，供 /usr 使用 |

样机 128 MiB NAND，页 2048，OOB 128，擦除块 131072，LEB 126976 字节。[Linux UBI 与 UBIFS](https://docs.kernel.org/filesystems/ubifs.html)

已有扩容版不要重跑首次安装。普通 sysupgrade、强刷、原厂恢复和混用不同版本镜像都可能破坏布局。系统启动确认服务会在满足条件后清零原厂环境中的槽 0 尝试计数。不要手工写引导、环境或校准分区。

校验、挂载或写入失败时不要继续下一阶段。保持 RAM 系统运行，留存串口错误和本机备份。若已失去系统但仍能进入原厂 U-Boot，可重做本页第 2 节进入救援环境，检查 `cat /proc/mtd` 与 `ubinfo -a`。不要反复开关电源尝试切槽。

</details>
