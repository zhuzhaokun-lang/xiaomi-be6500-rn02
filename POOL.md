# 小米 BE6500 RN02 跨卷版 R1

仅限 **RN02、128 MiB NAND、原厂 U-Boot、槽 0**。三卷共用，样机冷启动后可用约 **65.35 MiB**。

**会清空设置和已装插件。** 先另存重要文件。不要在小米后台或 LuCI 上传 ZIP、BIN，不要强刷。写入时保持供电，失败后可能需要 TTL 救援。

## 第一次刷机 · 小米原厂 1.0.64

1. 准备网线和匹配主板电平的 TTL。下载 [v3 首刷包](https://github.com/zhuzhaokun-lang/xiaomi-be6500-rn02/releases/download/rn02-v3/rn02-v3-firmware.zip)，按 [v3 首刷步骤](https://github.com/zhuzhaokun-lang/xiaomi-be6500-rn02/blob/rn02-v3/FLASH.md) 完成 RAM 启动、备份、安装和插件区初始化。最后一步会清除小米备用系统。
2. 看到 `RN02 plugin mounts OK` 并正常启动 v3 后，再按下方升级。**只有原厂 SSH 还不能直接刷跨卷版。**

## 已装本仓库完整 v3 · 网线 SSH 免 TTL

1. 拔掉 WAN。Linux 电脑用网线直连 LAN，地址设为 `192.168.31.100/24`。确认可以通过 `ssh root@192.168.31.1` 登录后退出。不要通过 Wi-Fi 升级。
2. 下载并解压 [rn02-pool-r1.zip](https://github.com/zhuzhaokun-lang/xiaomi-be6500-rn02/releases/download/rn02-pool-r1/rn02-pool-r1.zip)，在有 `upgrade.sh` 的目录打开终端。需要 OpenSSH 9 或更新版本。

```sh
sh upgrade.sh
```

3. 输入 `LAN`，按提示登录。脚本把设置和软件包清单备份到电脑上一级目录的 `rn02-private-backup.*`，内存不足时会暂停 Wi-Fi。确认备份可用且预检通过后，输入 `REBUILD-RN02` 开始写入。
4. SSH 会断开。等待自动重启，期间不要拔电。打开 [中文 LuCI](http://192.168.31.1/)，用户名 `root`，**首次密码留空**。立即设置管理密码。**无线默认关闭**，在「网络 → 无线」为两路 Wi-Fi 设置加密和密码，再启用。在「系统 → 软件包」查看共享空间。5 GHz 可能需要等待雷达检测。

若校验失败就停下。升级后 SSH 主机指纹会变化，请先核实设备。不要整包恢复旧挂载设置。已装跨卷版无需再运行脚本。

样机已通过有线 SSH 迁移和断电冷启动。公开包去除了固定无线密码，已从公开 v3 模拟升级并重启验证，未在另一台实机上完整复测。此包不含个人设置或备份。
