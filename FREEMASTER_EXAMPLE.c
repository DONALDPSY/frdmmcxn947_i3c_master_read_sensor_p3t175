/*
 * FreeMASTER Integration Example for I3C Temperature Sensor
 * 
 * 本文件展示了如何在 I3C 温度传感器程序中集成 FreeMASTER
 * 
 * 前提条件：
 * 1. 复制 MCXN947_Project 中的 freemaster 文件夹到 I3C 项目
 * 2. 在 CMakeLists.txt 中添加 FreeMASTER 源文件
 * 3. 修改 CMakeLists.txt 的 include 目录
 */

#include "freemaster.h"
#include "freemaster_serial_lpuart.h"

/*============================================================================*/
/* 1. 定义全局变量 - FreeMASTER 会通过 ELF 符号表找到这些变量 */
/*============================================================================*/

/* 温度传感器数据 */
volatile double g_temperature_value = 0.0;      /* 当前温度值 */
volatile uint32_t g_temperature_update_count = 0; /* 更新计数 */

/* LED 状态 */
volatile uint8_t g_led_red_state = 0;            /* 1=亮，0=灭 */
volatile uint8_t g_led_green_state = 0;
volatile uint8_t g_led_blue_state = 0;

/* 按键状态 */
volatile uint8_t g_button_pressed_count = 0;     /* 按键按压次数 */
volatile uint32_t g_button_last_press_time = 0;  /* 上次按键时间 */

/* 系统状态 */
volatile uint8_t g_system_status = 0;            /* 0=正常，1=出错 */
volatile uint32_t g_uptime_seconds = 0;          /* 系统运行时间 */

/*============================================================================*/
/* 2. FreeMASTER 通讯层初始化 */
/*============================================================================*/

static void init_freemaster_lpuart(void)
{
    lpuart_config_t config;

    /*
     * 获取 LPUART 的默认配置
     * 默认：115200 波特率，无奇偶校验，1 个停止位
     */
    LPUART_GetDefaultConfig(&config);
    config.baudRate_Bps = 115200U;
    config.enableTx     = true;   /* 启用发送 */
    config.enableRx     = true;   /* 启用接收 */

    /*
     * 初始化硬件 UART
     * BOARD_DEBUG_UART_BASEADDR: UART 基址（通常是 LPUART2）
     * BOARD_DEBUG_UART_CLK_FREQ: UART 时钟频率
     */
    LPUART_Init((LPUART_Type *)BOARD_DEBUG_UART_BASEADDR, 
                &config, 
                BOARD_DEBUG_UART_CLK_FREQ);

    /*
     * 注册 UART 端口到 FreeMASTER 库
     * FreeMASTER 会通过这个函数获知使用哪个 UART 进行通讯
     */
    FMSTR_SerialSetBaseAddress((LPUART_Type *)BOARD_DEBUG_UART_BASEADDR);
    
    printf("[INFO] FreeMASTER LPUART initialized at 115200 baud\n");
}

/*============================================================================*/
/* 3. 主程序集成示例 */
/*============================================================================*/

void main_freemaster_example(void)
{
    /* 初始化硬件 */
    BOARD_InitHardware();
    
    /* 1. 初始化 FreeMASTER 通讯层 */
    init_freemaster_lpuart();
    
    /* 2. 初始化 FreeMASTER 库 */
    /*
     * 重要！这个函数必须在通讯层初始化之后调用
     * 它会初始化 FreeMASTER 的内部状态机
     */
    FMSTR_Init();
    
    printf("[INFO] FreeMASTER initialized successfully\n");
    printf("[INFO] Connect via: COM port at 115200 baud\n");

    uint32_t loop_count = 0;

    /* 主循环 */
    while(1)
    {
        loop_count++;
        
        /* ================================================================ */
        /* 你的业务代码 */
        /* ================================================================ */
        
        /* 更新温度值（示例） */
        if(loop_count % 300 == 0)  /* 每 3 秒 */
        {
            g_temperature_value = read_temperature_from_sensor();
            g_temperature_update_count++;
        }
        
        /* 处理 LED 状态 */
        update_led_states();
        
        /* 更新系统运行时间 */
        g_uptime_seconds++;
        
        /* ================================================================ */
        /* 关键！必须在主循环中调用 FMSTR_Poll() */
        /* ================================================================ */
        /*
         * 功能：
         * - 接收来自 PC 的 FreeMASTER 命令
         * - 处理变量读写请求
         * - 发送数据给 PC
         * 
         * 建议：至少每 10 毫秒调用一次，以确保响应及时
         */
        FMSTR_Poll();
        
        /* 小延迟 */
        SDK_DelayAtLeastUs(10000, CLOCK_GetCoreSysClkFreq());  /* 10ms */
    }
}

/*============================================================================*/
/* 4. FreeMASTER 中变量的组织 */
/*============================================================================*/

/*
 * 在 FreeMASTER PC 工具中，可以按照以下方式访问这些变量：
 * 
 * 温度数据组：
 *   - g_temperature_value        (double)  当前温度值
 *   - g_temperature_update_count (uint32)  更新次数
 * 
 * LED 控制组：
 *   - g_led_red_state   (uint8)   红灯状态
 *   - g_led_green_state (uint8)   绿灯状态
 *   - g_led_blue_state  (uint8)   蓝灯状态
 * 
 * 按键和系统状态组：
 *   - g_button_pressed_count     (uint32)  按键按压总次数
 *   - g_button_last_press_time   (uint32)  最后按键时间
 *   - g_system_status            (uint8)   系统状态
 *   - g_uptime_seconds           (uint32)  系统运行时间
 */

/*============================================================================*/
/* 5. 在 FreeMASTER 中使用这些变量的步骤 */
/*============================================================================*/

/*
 * 步骤 1: 编译程序
 *   - 生成包含所有符号的 .elf 文件
 *   - 确保所有上述全局变量都包含在符号表中
 * 
 * 步骤 2: 启动 FreeMASTER PC 工具
 *   - File → New Project
 *   - 选择通讯方式：UART
 *   - 选择 COM 端口：COM9（或你的端口）
 *   - 波特率：115200
 * 
 * 步骤 3: 加载 ELF 文件
 *   - Project → ELF File
 *   - 选择编译生成的 .elf 文件
 *   - FreeMASTER 会解析所有全局符号
 * 
 * 步骤 4: 连接设备
 *   - 点击 "Connect" 按钮
 *   - 观察状态栏，应显示 "Connected"
 * 
 * 步骤 5: 添加变量到监控
 *   - 左侧 Signals 面板
 *   - 搜索 "g_temperature_value"
 *   - 双击添加
 *   - 或拖到图表区域
 * 
 * 步骤 6: 实时观察
 *   - 图表会实时更新变量值
 *   - 可以记录数据到文件
 *   - 可以设置告警条件
 */

/*============================================================================*/
/* 6. 常见问题 */
/*============================================================================*/

/*
 * Q1: 为什么连接失败？
 * A: 检查以下几点：
 *    1. 波特率是否为 115200
 *    2. COM 端口是否正确
 *    3. ELF 文件是否是最新编译的
 *    4. 是否调用了 FMSTR_Init()
 *    5. 主循环中是否有 FMSTR_Poll()
 * 
 * Q2: 为什么看不到我的变量？
 * A: 检查以下几点：
 *    1. 变量必须是全局的（在函数外定义）
 *    2. 变量必须用 volatile 修饰
 *    3. 变量名前面加 "g_" 前缀，便于 FreeMASTER 中搜索
 *    4. 重新编译并加载新的 ELF 文件
 * 
 * Q3: 数据更新不及时？
 * A: 增加 FMSTR_Poll() 的调用频率
 *    建议至少每 10 毫秒调用一次
 * 
 * Q4: 如何修改 FreeMASTER 中的变量值？
 * A: 在 Signals 面板中右键选择 "Write"
 *    或在图表上双击输入新值
 *    变量会立即更新
 */

/*============================================================================*/
/* 7. 最佳实践 */
/*============================================================================*/

/*
 * 1. 全局变量命名规范
 *    - 前缀 "g_"：表示全局变量
 *    - 描述性名字：g_motor_speed, g_temperature_value
 *    - 使用 volatile：防止编译器优化
 * 
 * 2. 主循环设计
 *    while(1) {
 *        // 业务代码
 *        
 *        FMSTR_Poll();  // 定期调用
 *        
 *        // 小延迟，避免占用 100% CPU
 *        small_delay();
 *    }
 * 
 * 3. 数据更新策略
 *    - 定期更新关键变量
 *    - 使用计数器控制更新频率
 *    - 避免在中断中修改 FreeMASTER 监控的变量
 * 
 * 4. 调试技巧
 *    - 使用 FreeMASTER 的数据记录功能
 *    - 设置变量告警条件
 *    - 观察变量之间的关系（使用 XY 图）
 */

