# 第 1 步 · 原厂首刷（过渡安装）

**[原厂 1.0.64 如何开启 SSH（作者原文）](https://github.com/zhuzhaokun-lang/xiaomi-be6500-rn02/releases/tag/rn02-r1)**

原文在发布页开头。本文第 3 步的 SSH 连接到第 2 步启动的内存系统。仅开启原厂 SSH 仍不能直接刷入 R1。

**仅限机身标明 RN02、原厂 1.0.64、原厂 U-Boot 已稳定使用槽 0 的设备。** 样机分阶段完成安装。下方整套直刷流程只做了离线校验，按实验方案处理。非零坏块、其他 NAND、其他槽位或其他引导程序请停在备份前。刷写会清空设置，最后一步会删除备用系统。不能通过 Reset 恢复小米系统。

## 1 · 电脑准备

- 解压 [R1 固件包](https://github.com/zhuzhaokun-lang/xiaomi-be6500-rn02/releases/download/rn02-r1/rn02-r1-firmware.zip)，进入 `01-first` 目录。下文所有电脑端操作都从这里开始。用 Linux 电脑执行 `node verify.cjs`（Node.js 24）或 `(cd images && sha256sum -c SHA256SUMS)`。全部通过才继续。
- 电脑有线口设为 `192.168.31.100/24`，网线直连路由器第 2 口。拔掉 WAN。电脑 TFTP 根目录只放 `images/rn02-tx-ram.itb` 的副本，命名为 `initramfs.itb`。
- 断电接 TTL。先确认主板逻辑电平，匹配后接 GND、TX ↔ RX、RX ↔ TX，**不接 VCC，不直接用 3.3 V 或 5 V 发送**。串口为 115200、8N1、无流控。[UART 接线与电平说明](https://ubuntu.com/hardware/docs/boards/how-to/special_hardware/uart-console/)

## 2 · 先启动内存系统

上电时按空格，看到 `IPQ5332#` 后逐行执行。

```text
printenv bootcmd flag_boot_rootfs flag_last_success flag_boot_success flag_ota_reboot autostart
```

应为 `bootmiwifi` 和 `0 0 1 0`，autostart 未设置或关闭。若不同，停止。以下变量只在内存中设置，不执行 saveenv。原厂引导自身可能更新启动计数。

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

进入 Linux 后按回车。仅试用可停在这里，断电即退出 RAM。不要把 RAM 镜像写进闪存。继续安装前在串口运行 `passwd`，给本次 RAM 系统设置临时密码。每次进入不同系统时通过串口核实 SSH 主机指纹。只在可信的隔离环境操作。

## 3 · 备份并写入系统

以下命令在**电脑的解压目录**逐段执行。看到报错立即停下，保持供电和串口连接。备份含设备私密数据，留在本地。先确认有适用于自己机器的恢复方案，备份文件不能直接当刷机包用。

```sh
R=root@192.168.31.1
ssh "$R" 'mkdir -p /tmp/rn02/backup'
scp -O check.sh stage.sh "$R":/tmp/rn02/
ssh "$R" 'sh /tmp/rn02/check.sh'
```

看到 `RN02 RAM layout OK` 再备份。电脑需有足够空间，备份期间不要重启。

```sh
sh backup.sh ../rn02-backup
```

看到 `Backup hashes verified` 再继续。将备份校验值和固件传到 RAM。只会上传摘要，不上传备份内容。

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

出现 `OK erase-19` 后执行 `ssh "$R" 'sync && reboot'`，让倒计时自然结束。首次启动等初始化完成，打开 [LuCI](http://192.168.31.1/)，以 `root` 登录，密码留空，立即设置新密码并设置两路 Wi-Fi。暂时不要安装插件。

## 4 · 确认开机，再启用插件区

成功启动后，在电脑执行以下命令。在串口核对新系统的 SSH 指纹。先确认后台、有线和无线工作正常，再断电重启一次，验证无按键可启动。

```sh
ssh "$R" 'sh -s' < verify-boot.sh > slot0-check.txt && tail -n 1 slot0-check.txt > slot0-ok
cat slot0-ok
```

只有最后一行显示 `RN02 slot 0 and ROM OK` 才继续。**下一步会永久清除 mtd20 的小米备用系统。** 再按第 2 步进入 RAM，设置临时密码。保留首次备份，再备份当前 mtd20。

```sh
ssh "$R" 'mkdir -p /tmp/rn02/backup'
scp -O check.sh stage.sh slot0-ok "$R":/tmp/rn02/
ssh "$R" 'sh /tmp/rn02/check.sh'
sh backup.sh ../rn02-before-plugins refresh20
scp -O ../rn02-before-plugins/mtd20.sha256 "$R":/tmp/rn02/backup/
ssh "$R" 'sh /tmp/rn02/stage.sh erase-backup-slot-20'
```

出现 `OK erase-backup-slot-20` 后执行 `ssh "$R" 'sync && reboot'`。正常启动后执行 `ssh "$R" 'sh -s -- full' < verify-boot.sh`，出现 `RN02 plugin mounts OK` 后即可使用 **系统 → 软件包**。不再需要连接 TTL。

确认出现 `RN02 plugin mounts OK` 且系统能正常启动后，继续[第 2 步 · 升级到 R1](POOL.md)。不要重复第 1 步。

<details>
<summary>分区与停机条件</summary>

| 分区 | 偏移（字节） | 容量 | 卷与用途 |
|---|---:|---:|---|
| mtd19 rootfs | 17039360 | 42 MiB | kernel · 50 LEB，rootfs_data · 262 LEB |
| mtd23 overlay | 106168320 | 26.75 MiB | rn02_rom · 128 LEB，cfg · 62 LEB，供 /www 使用 |
| mtd20 rootfs_1 | 61079552 | 42 MiB | rn02_plugins · 312 LEB，供 /usr 使用 |

样机 128 MiB NAND，页 2048，OOB 128，擦除块 131072，LEB 126976 字节。[Linux UBI 与 UBIFS](https://docs.kernel.org/filesystems/ubifs.html)

已有扩容版不要重跑首次安装。普通 sysupgrade、强刷、原厂恢复和混用不同版本镜像都可能破坏布局。系统启动确认服务会在满足条件后清零原厂环境中的槽 0 尝试计数。不要手工写引导、环境或校准分区。

校验、挂载或写入失败时不要继续下一阶段。保持 RAM 系统运行，留存串口错误和本机备份。若已失去系统但仍能进入原厂 U-Boot，可重做第 2 步进入救援环境，检查 `cat /proc/mtd` 与 `ubinfo -a`。不要反复开关电源尝试切槽。

</details>
