# 构建 1.6.4 公开版

**只编译，不要直接点击 Arduino 上传，也不要写入合并镜像或整片擦除。** 本项目使用定制布局。相同型号的原厂板也可能使用不同分区。仓库不包含引导程序、个人备份或通用刷机包。

1. 安装 Arduino-ESP32 3.3.11、GFX Library for Arduino 1.7.0 和 ArduinoJson 7.3.2。选择 ESP32S3 Dev Module，16 MB Flash、OPI PSRAM、Hardware CDC and JTAG、USB CDC On Boot，DIO 80 MHz。
2. 从仓库根目录运行以下 Arduino CLI 编译示例。路径包含空格时建议先将工程放到无空格路径。编译时保留项目内 partitions.csv，音频头文件搜索路径和静态库必须同时加入。

~~~sh
arduino-cli compile --fqbn esp32:esp32:esp32s3:FlashSize=16M,PSRAM=opi,PartitionScheme=app3M_fat9M_16MB,USBMode=hwcdc,CDCOnBoot=cdc --build-property "compiler.cpp.extra_flags=-I$PWD/EspAudio" --build-property "compiler.c.elf.libs=$PWD/EspAudio/libesp_audio_codec.a @{compiler.sdk.path}/flags/ld_libs" --build-path build BtcPocket
~~~

3. 若本地平台配方没有引用 compiler.c.elf.libs，请检查详细链接输出。实际验证使用本地 ESP32-S3 工具链，在链接命令的 --start-group 和 --end-group 之间、应用对象文件之后添加 EspAudio/libesp_audio_codec.a。上面的 CLI 示例未在全新环境验证。
4. 检查应用小于 0x1D0000 字节。公开版用已有工具链重新编译链接成功，应用 1,666,752 字节。未将公开版刷入实机。

## 分区核对

开发机的应用位于 0x800000，NVS 位于 0x9D0000。只有确认引导、分区表、板型和备份全部匹配的同布局设备，才适用仅更新应用的方式。首次移植请先备份并验证整片 Flash，按目标板实际布局规划，切勿直接照搬偏移。调试串口 115200。
