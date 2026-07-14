# RK3588 基础框架构建

当前阶段的目标是先在 RK3588/通用 ARM64 Linux 上跑通完整软件框架：

```text
CSV 模拟三轴数据
  -> CWT 与三轴融合
  -> ONNX Runtime CPU 推理
  -> 分类结果、日志和线程队列
```

RKNN、RGA、NPU 核绑定、板载 GPIO、OLED、PWM、RS485 和真实 AD4134
采集尚未接入。相关上层接口保留，后续可以在不改业务调用的情况下增加平台后端。

## 1. 板卡环境

推荐先在 RK3588 的 Ubuntu/Debian 系统上原生编译。常见基础依赖包括：

```bash
sudo apt update
sudo apt install build-essential cmake pkg-config libopencv-dev libfftw3-dev libjpeg-dev
```

还需要 ARM64 版 ONNX Runtime C/C++ 开发文件。若安装包没有提供 CMake
配置，可将头文件和动态库放在同一根目录，例如：

```text
/opt/onnxruntime/
  include/onnxruntime_cxx_api.h
  lib/libonnxruntime.so
```

然后设置：

```bash
export ONNXRUNTIME_ROOT=/opt/onnxruntime
```

## 2. 配置和编译

在 `multi_project_system` 目录执行：

```bash
cmake -S . -B build-rk3588 \
  -DCMAKE_BUILD_TYPE=Release \
  -DTARGET_PLATFORM=RK3588 \
  -DINFERENCE_BACKEND=ONNX \
  -DBEARING_VIBRATION_PROJECT=ON \
  -DFIRE_DETECTION_PROJECT=OFF \
  -DENABLE_RPI_IO=OFF \
  -DENABLE_OLED=OFF \
  -DENABLE_AD4134=OFF

cmake --build build-rk3588 -j$(nproc)
```

也可以使用等价的辅助脚本：

```bash
bash scripts/build_rk3588_foundation.sh
```

不要复用项目中旧的 `build/`，其中保存的是树莓派环境和路径缓存。

## 3. 模拟数据运行

从 `multi_project_system` 根目录运行：

```bash
./build-rk3588/multi_project_system \
  --simulate datas/BearingVibration/data1_50k.csv
```

程序默认加载：

```text
models/bearing_vibration/bearing_vibration_model.onnx
```

CMake 也会把 `models/` 复制到可执行文件所在目录，因此进入
`build-rk3588/` 后启动也可以找到模型。

如果不传 `--simulate`，程序会明确报告 AD4134 后端未启用。当前阶段这是预期
行为，不应安装 wiringPi 来绕过。

## 4. 当前编译开关

| 选项 | RK3588基础阶段 | 说明 |
|---|---:|---|
| `TARGET_PLATFORM` | `RK3588` | 选择通用RK3588构建配置 |
| `INFERENCE_BACKEND` | `ONNX` | 暂时使用CPU推理 |
| `ENABLE_RPI_IO` | `OFF` | 不编译树莓派GPIO依赖 |
| `ENABLE_OLED` | `OFF` | 使用OLED空实现 |
| `ENABLE_AD4134` | `OFF` | 使用CSV模拟采集 |
| `ENABLE_NATIVE_OPTIMIZATION` | `OFF` | 交叉编译时必须关闭；确认原生编译后可单独测试 |

## 5. 后续RK3588阶段

1. 使用 FP32 ONNX 生成 RKNN FP16，并验证四类输出。
2. 在 `AIModelFramework` 内增加 RKNN 后端，保持现有 `load_model()` 和
   `infer()` 接口不变。
3. 使用代表性校准图片生成 RKNN INT8，比较 ONNX/RKNN 输出。
4. 根据具体板卡原理图和设备树，使用 `spidev`、`libgpiod` 等实现真实
   AD4134采集和外围输出。
5. 功能稳定后，再建立带板卡sysroot的PC交叉编译工具链。
