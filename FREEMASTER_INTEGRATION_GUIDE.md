# FreeMASTER 集成指南

## 📚 概述
FreeMASTER 是 NXP 提供的实时调试和数据监控工具。它通过串口与嵌入式系统通信，实现：
- ✅ 实时变量观察和修改
- ✅ 数据记录和图表绘制
- ✅ 内存访问和修改
- ✅ 性能分析

---

## 🔧 FreeMASTER 在当前 I3C 程序中的集成

### 问题分析
当前 I3C 程序缺少 FreeMASTER 库文件，所以无法直接集成。

### 解决方案：在 MCXN947_Project 中学习 FreeMASTER

#### 步骤 1：打开 MCXN947_Project
```
d:\nxp\MCXN947_Project\source\main.c
```

#### 步骤 2：查看 FreeMASTER 的关键代码

**文件包含 (Line 10-11):**
```c
#include "freemaster.h"
#include "freemaster_serial_lpuart.h"
```

**初始化函数 (Line 129-130):**
```c
init_freemaster_lpuart();    // UART 层初始化
FMSTR_Init();                 // FreeMASTER 库初始化
```

**轮询函数 (Line 169):**
```c
FMSTR_Poll();  // 必须在主循环中调用，处理 FreeMASTER 命令
```

---

## 💡 FreeMASTER 的三个核心要素

### 1️⃣ 通信层初始化 - `init_freemaster_lpuart()`
```c
static void init_freemaster_lpuart(void)
{
    lpuart_config_t config;
    LPUART_GetDefaultConfig(&config);
    config.baudRate_Bps = 115200U;
    config.enableTx = false;
    config.enableRx = false;
    
    // 初始化硬件 UART
    LPUART_Init((LPUART_Type *)BOARD_DEBUG_UART_BASEADDR, &config, BOARD_DEBUG_UART_CLK_FREQ);
    
    // 告诉 FreeMASTER 使用哪个 UART 端口
    FMSTR_SerialSetBaseAddress((LPUART_Type *)BOARD_DEBUG_UART_BASEADDR);
}
```

**作用：** 配置串口硬件，建立与 FreeMASTER PC 工具的物理连接

---

### 2️⃣ 库初始化 - `FMSTR_Init()`
在主函数中调用：
```c
FMSTR_Init();
```

**作用：** 
- 初始化 FreeMASTER 的内部状态机
- 准备接收 PC 端的命令
- 建立握手协议

---

### 3️⃣ 主循环轮询 - `FMSTR_Poll()`
在主循环中定期调用：
```c
while(1) {
    // 你的业务代码
    
    FMSTR_Poll();  // 处理 FreeMASTER 命令
    
    // 继续其他工作
}
```

**作用：**
- 接收来自 PC 的命令
- 处理变量读写请求
- 发送数据给 PC

---

## 🎯 在 FreeMASTER 中观察变量的流程

### PC 端流程：
```
打开 FreeMASTER 
  ↓
新建项目 → 选择 COM 端口 → 加载 ELF 文件
  ↓
搜索全局变量 (g_temperature_value 等)
  ↓
添加到监控面板
  ↓
实时观察变量变化 📊
```

### 嵌入式端要求：
```
1. 定义全局变量 ← 重要！必须是全局的
   volatile double g_temperature_value = 0.0;

2. 定期更新变量
   g_temperature_value = 读取的温度值;

3. 调用 FMSTR_Poll()
   在主循环中周期性调用
```

---

## 📊 变量定义示例

### ❌ 错误方式（本地变量，FreeMASTER 看不到）
```c
int main() {
    double temperature;  // 本地变量 ❌
    temperature = 25.5;
}
```

### ✅ 正确方式（全局变量，FreeMASTER 可以看到）
```c
// 在函数外定义
volatile double g_temperature_value = 0.0;

int main() {
    g_temperature_value = 25.5;  // 赋值给全局变量 ✅
}
```

---

## 🔌 连接 FreeMASTER 的步骤

1. **编译程序**
   - 生成 `.elf` 文件
   - 包含全部符号信息

2. **下载到开发板**
   - 使用 LinkServer 或其他调试工具

3. **打开 FreeMASTER**
   - File → New Project
   - 选择通讯方式（UART）
   - 选择正确的 COM 端口
   - 设置波特率 115200

4. **加载 ELF 文件**
   - Project → ELF File
   - 选择编译生成的 `.elf` 文件

5. **连接**
   - 点击 "Connect" 按钮
   - FreeMASTER 会与开发板进行握手

6. **监控变量**
   - 在 Signals 面板中搜索变量名
   - 添加到图表或表格
   - 实时观察数据

---

## 🐛 常见问题排查

| 问题 | 原因 | 解决方案 |
|------|------|--------|
| 连接失败 | ELF 文件版本不对 | 重新编译，重新加载 ELF |
| 看不到变量 | 变量是本地变量 | 改为全局变量，加 `volatile` |
| 数据更新很慢 | FMSTR_Poll() 调用不频繁 | 在主循环中更频繁地调用 |
| 乱码或连接断开 | 波特率不匹配 | 检查 115200 配置 |

---

## 📝 学习任务

### 任务 1：理解 FMSTR_Poll() 的重要性
在 MCXN947_Project 中搜索所有 `FMSTR_Poll()` 的调用位置。

### 任务 2：识别所有全局变量
查看 MCXN947_Project 中用 `volatile` 修饰的全局变量，这些都可以被 FreeMASTER 观察。

### 任务 3：实践操作
1. 打开 MCXN947_Project 的 FreeMASTER 项目配置
2. 查看其通讯配置和变量监控设置
3. 了解如何在 FreeMASTER 中添加变量到监控列表

---

## 🎓 总结

FreeMASTER 需要三个必要条件才能工作：

```
✅ 条件 1: 初始化通讯层 (init_freemaster_lpuart)
         ↓
✅ 条件 2: 初始化 FreeMASTER 库 (FMSTR_Init)
         ↓
✅ 条件 3: 主循环中周期性轮询 (FMSTR_Poll)
         ↓
✅ 结果: FreeMASTER PC 工具可以连接并实时监控
```

---

## 📚 参考资源

- NXP FreeMASTER 官方文档：在 MCXN947_Project/freemaster 目录下
- SDK 示例：d:\nxp\frdmmcxn947_fmstr_example_uart_cm33_core0
- MCXN947_Project 完整实现参考

