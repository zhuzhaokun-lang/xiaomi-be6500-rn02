# 小米 BE6500 RN02 · ImmortalWrt

**[下载固件](https://github.com/zhuzhaokun-lang/xiaomi-be6500-rn02/releases/tag/rn02-v3)　[刷机方法](FLASH.md)　[校验文件](SHA256SUMS)**

只适用于 **RN02**，原厂 U-Boot，128 MiB NAND。实验版，需拆机接 TTL，网线传输，无需 USB 存储。请勿在小米后台或 LuCI 直接上传刷写。

| 项目 | 默认值 |
| --- | --- |
| 后台 | [192.168.31.1](http://192.168.31.1/) · 中文 LuCI |
| 用户名 | `root` |
| 密码 | **留空**。首次使用只接电脑，立即设置管理密码和 Wi-Fi 加密 |
| 网口 | 1–3 口 LAN，4 口 WAN（DHCP） |
| 无线 | 2.4 GHz 和 5 GHz |
| 插件 | 系统 → 软件包（APK） |

样机可用空间约为插件程序 **31.27 MiB**、插件网页 **4.71 MiB**、系统与配置 **25.82 MiB**。三个区域独立使用。

> **刷机有变砖风险。** 完整安装会清空原系统、配置和备用系统。公开包已离线校验，尚未在另一台原厂机上完整验证。没有串口恢复能力请勿刷写。

ImmortalWrt SNAPSHOT r0-8cfdd7f · Linux 6.18.67 · [源码与构建](BUILD.md)
