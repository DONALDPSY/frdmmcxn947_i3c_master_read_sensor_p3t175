/*
 * Copyright 2022, 2025 NXP
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

/*  Standard C Included Files */
#include <string.h>
#include <stdio.h>
/*  SDK Included Files */
#include "fsl_debug_console.h"
#include "fsl_p3t1755.h"
#include "fsl_i3c.h"
#include "fsl_gpio.h"
#include "board.h"
#include "app.h"

/*******************************************************************************
 * Definitions
 ******************************************************************************/
#define I3C_TIME_OUT_INDEX 100000000U

#define SENSOR_ADDR 0x08U
#define CCC_RSTDAA  0x06U
#define CCC_SETDASA 0x87

/* LED GPIO Definitions */
#define RED_LED_GPIO     GPIO0
#define RED_LED_PORT     0U
#define RED_LED_PIN      10U

#define GREEN_LED_GPIO   GPIO0
#define GREEN_LED_PORT   0U
#define GREEN_LED_PIN    27U

#define BLUE_LED_GPIO    GPIO1
#define BLUE_LED_PORT    1U
#define BLUE_LED_PIN     2U

/* Button GPIO Definition */
#define BUTTON_GPIO      GPIO0
#define BUTTON_PORT      0U
#define BUTTON_PIN       6U

/* Debounce and timing definitions */
#define DEBOUNCE_TIME_MS 20U
#define BUTTON_CHECK_INTERVAL_MS 10U

/* Enable UART logging */
#define APP_ENABLE_UART_LOG 0

/*******************************************************************************
 * Prototypes
 ******************************************************************************/
static void i3c_master_callback(I3C_Type *base, i3c_master_handle_t *handle, status_t status, void *userData);
static void GPIO_Init(void);
static void LED_Off_All(void);
static void LED_Set_Color(uint8_t color);
static uint8_t Button_Debounce(void);
/*******************************************************************************
 * Variables
 ******************************************************************************/
volatile status_t g_completionStatus;
volatile bool g_masterCompletionFlag;
i3c_master_handle_t g_i3c_m_handle;
p3t1755_handle_t p3t1755Handle;

/* LED state tracking */
volatile uint8_t g_current_led_color = 0;  /* 0=off, 1=red, 2=green, 3=blue */

/* Button state tracking for debouncing */
volatile uint8_t g_button_last_state = 1;  /* 1=released, 0=pressed */
volatile uint32_t g_button_press_count = 0;

const i3c_master_transfer_callback_t masterCallback = {
    .slave2Master = NULL, .ibiCallback = NULL, .transferComplete = i3c_master_callback};

/*******************************************************************************
 * Code
 ******************************************************************************/
static void i3c_master_callback(I3C_Type *base, i3c_master_handle_t *handle, status_t status, void *userData)
{
    if (status == kStatus_Success)
    {
        g_masterCompletionFlag = true;
    }

    g_completionStatus = status;
}

/*!
 * @brief Send data to UART for FreeMASTER
 */
/*
static void UART_SendString(const char *str)
{
#if APP_ENABLE_UART_LOG
    PRINTF("%s", str);
#else
    (void)str;
#endif
}
*/

/*!
 * @brief Initialize GPIO for LEDs and Button
 */
static void GPIO_Init(void)
{
    /* Enable GPIO clocks - handled by BOARD_InitHardware() */
    
    /* Configure LED pins as outputs (GPIO mode, output direction) */
    gpio_pin_config_t ledConfig = {
        kGPIO_DigitalOutput, 
        1U  /* Initial output state: high (LED off) */
    };
    
    GPIO_PinInit(RED_LED_GPIO, RED_LED_PIN, &ledConfig);
    GPIO_PinInit(GREEN_LED_GPIO, GREEN_LED_PIN, &ledConfig);
    GPIO_PinInit(BLUE_LED_GPIO, BLUE_LED_PIN, &ledConfig);
    
    /* Configure button pin as input */
    gpio_pin_config_t buttonConfig = {
        kGPIO_DigitalInput,
        0U
    };
    GPIO_PinInit(BUTTON_GPIO, BUTTON_PIN, &buttonConfig);
}

/*!
 * @brief Turn off all LEDs
 */
static void LED_Off_All(void)
{
    /* Set all pins to high (LED off) */
    GPIO_PinWrite(RED_LED_GPIO, RED_LED_PIN, 1U);
    GPIO_PinWrite(GREEN_LED_GPIO, GREEN_LED_PIN, 1U);
    GPIO_PinWrite(BLUE_LED_GPIO, BLUE_LED_PIN, 1U);
}

/*!
 * @brief Set LED color (1=red, 2=green, 3=blue, others=off)
 */
static void LED_Set_Color(uint8_t color)
{
    LED_Off_All();  /* Turn off all first */
    
    switch(color)
    {
        case 1:  /* Red LED on */
            GPIO_PinWrite(RED_LED_GPIO, RED_LED_PIN, 0U);
            break;
        case 2:  /* Green LED on */
            GPIO_PinWrite(GREEN_LED_GPIO, GREEN_LED_PIN, 0U);
            break;
        case 3:  /* Blue LED on */
            GPIO_PinWrite(BLUE_LED_GPIO, BLUE_LED_PIN, 0U);
            break;
        default:  /* All off */
            break;
    }
}

/*!
 * @brief Button debounce function
 * Returns 1 if button press detected (confirmed after debounce)
 */
static uint8_t Button_Debounce(void)
{
    uint8_t current_state = GPIO_PinRead(BUTTON_GPIO, BUTTON_PIN);
    
    /* Detect falling edge (button pressed from released state) */
    if ((g_button_last_state == 1) && (current_state == 0))
    {
        /* Start counting for debounce */
        uint32_t debounce_count = DEBOUNCE_TIME_MS / BUTTON_CHECK_INTERVAL_MS;
        
        while(debounce_count > 0)
        {
            SDK_DelayAtLeastUs(BUTTON_CHECK_INTERVAL_MS * 1000, CLOCK_GetCoreSysClkFreq());
            current_state = GPIO_PinRead(BUTTON_GPIO, BUTTON_PIN);
            
            /* If pin goes high during debounce, it's a glitch */
            if (current_state == 1)
            {
                g_button_last_state = current_state;
                return 0;  /* Not a valid press */
            }
            debounce_count--;
        }
        
        /* Valid press detected */
        g_button_last_state = 0;
        return 1;
    }
    
    /* Detect rising edge (button released) */
    if ((g_button_last_state == 0) && (current_state == 1))
    {
        uint32_t debounce_count = DEBOUNCE_TIME_MS / BUTTON_CHECK_INTERVAL_MS;
        
        while(debounce_count > 0)
        {
            SDK_DelayAtLeastUs(BUTTON_CHECK_INTERVAL_MS * 1000, CLOCK_GetCoreSysClkFreq());
            current_state = GPIO_PinRead(BUTTON_GPIO, BUTTON_PIN);
            
            if (current_state == 0)
            {
                g_button_last_state = current_state;
                return 0;
            }
            debounce_count--;
        }
        
        g_button_last_state = 1;
    }
    
    return 0;
}

status_t I3C_WriteSensor(uint8_t deviceAddress, uint32_t regAddress, uint8_t *regData, size_t dataSize)
{
    status_t result                  = kStatus_Success;
    i3c_master_transfer_t masterXfer = {0};
    uint32_t timeout                 = 0U;

    masterXfer.slaveAddress   = deviceAddress;
    masterXfer.direction      = kI3C_Write;
    masterXfer.busType        = kI3C_TypeI3CSdr;
    masterXfer.subaddress     = regAddress;
    masterXfer.subaddressSize = 1;
    masterXfer.data           = regData;
    masterXfer.dataSize       = dataSize;
    masterXfer.flags          = kI3C_TransferDefaultFlag;

    g_masterCompletionFlag = false;
    g_completionStatus     = kStatus_Success;
    result                 = I3C_MasterTransferNonBlocking(EXAMPLE_MASTER, &g_i3c_m_handle, &masterXfer);
    if (kStatus_Success != result)
    {
        return result;
    }

    while (!g_masterCompletionFlag)
    {
        timeout++;
        if ((g_completionStatus != kStatus_Success) || (timeout > I3C_TIME_OUT_INDEX))
        {
            break;
        }
    }

    if (timeout == I3C_TIME_OUT_INDEX)
    {
        result = kStatus_Timeout;
    }
    result = g_completionStatus;

    return result;
}

status_t I3C_ReadSensor(uint8_t deviceAddress, uint32_t regAddress, uint8_t *regData, size_t dataSize)
{
    status_t result                  = kStatus_Success;
    i3c_master_transfer_t masterXfer = {0};
    uint32_t timeout                 = 0U;

    masterXfer.slaveAddress   = deviceAddress;
    masterXfer.direction      = kI3C_Read;
    masterXfer.busType        = kI3C_TypeI3CSdr;
    masterXfer.subaddress     = regAddress;
    masterXfer.subaddressSize = 1;
    masterXfer.data           = regData;
    masterXfer.dataSize       = dataSize;
    masterXfer.flags          = kI3C_TransferDefaultFlag;

    g_masterCompletionFlag = false;
    g_completionStatus     = kStatus_Success;
    result                 = I3C_MasterTransferNonBlocking(EXAMPLE_MASTER, &g_i3c_m_handle, &masterXfer);
    if (kStatus_Success != result)
    {
        return result;
    }

    while (!g_masterCompletionFlag)
    {
        timeout++;
        if ((g_completionStatus != kStatus_Success) || (timeout > I3C_TIME_OUT_INDEX))
        {
            break;
        }
    }

    if (timeout == I3C_TIME_OUT_INDEX)
    {
        result = kStatus_Timeout;
    }
    result = g_completionStatus;

    return result;
}

status_t p3t1755_set_dynamic_address(void)
{
    status_t result                  = kStatus_Success;
    i3c_master_transfer_t masterXfer = {0};
    uint8_t g_master_txBuff[1];

    /* Reset dynamic address. */
    g_master_txBuff[0]      = CCC_RSTDAA;
    masterXfer.slaveAddress = 0x7E;
    masterXfer.data         = g_master_txBuff;
    masterXfer.dataSize     = 1;
    masterXfer.direction    = kI3C_Write;
    masterXfer.busType      = kI3C_TypeI3CSdr;
    masterXfer.flags        = kI3C_TransferDefaultFlag;
    result                  = I3C_MasterTransferBlocking(EXAMPLE_MASTER, &masterXfer);
    if (result != kStatus_Success)
    {
        return result;
    }

    /* Assign dynmic address. */
    memset(&masterXfer, 0, sizeof(masterXfer));
    g_master_txBuff[0]      = CCC_SETDASA;
    masterXfer.slaveAddress = 0x7E;
    masterXfer.data         = g_master_txBuff;
    masterXfer.dataSize     = 1;
    masterXfer.direction    = kI3C_Write;
    masterXfer.busType      = kI3C_TypeI3CSdr;
    masterXfer.flags        = kI3C_TransferNoStopFlag;
    result                  = I3C_MasterTransferBlocking(EXAMPLE_MASTER, &masterXfer);
    if (result != kStatus_Success)
    {
        return result;
    }

    memset(&masterXfer, 0, sizeof(masterXfer));
    g_master_txBuff[0]      = SENSOR_ADDR << 1;
    masterXfer.slaveAddress = SENSOR_SLAVE_ADDR;
    masterXfer.data         = g_master_txBuff;
    masterXfer.dataSize     = 1;
    masterXfer.direction    = kI3C_Write;
    masterXfer.busType      = kI3C_TypeI3CSdr;
    masterXfer.flags        = kI3C_TransferDefaultFlag;
    return I3C_MasterTransferBlocking(EXAMPLE_MASTER, &masterXfer);
}

/*!
 * @brief Main function
 */

int main(void)
{
    status_t result = kStatus_Success;
    i3c_master_config_t masterConfig;
    p3t1755_config_t p3t1755Config;
    double temperatureSample = 0.0;

    BOARD_InitHardware();
    
    /* Initialize GPIO for LEDs and Button */
    GPIO_Init();
    LED_Off_All();

    /* Startup message */

    I3C_MasterGetDefaultConfig(&masterConfig);
    masterConfig.baudRate_Hz.i2cBaud          = EXAMPLE_I2C_BAUDRATE;
    masterConfig.baudRate_Hz.i3cPushPullBaud  = EXAMPLE_I3C_PP_BAUDRATE;
    masterConfig.baudRate_Hz.i3cOpenDrainBaud = EXAMPLE_I3C_OD_BAUDRATE;
    masterConfig.enableOpenDrainStop          = false;
    masterConfig.disableTimeout               = true;
    I3C_MasterInit(EXAMPLE_MASTER, &masterConfig, I3C_MASTER_CLOCK_FREQUENCY);

    /* Create I3C handle. */
    I3C_MasterTransferCreateHandle(EXAMPLE_MASTER, &g_i3c_m_handle, &masterCallback, NULL);

    result = p3t1755_set_dynamic_address();
    if (result != kStatus_Success)
    {
    }
    else
    {
    }

    p3t1755Config.writeTransfer = I3C_WriteSensor;
    p3t1755Config.readTransfer  = I3C_ReadSensor;
    p3t1755Config.sensorAddress = SENSOR_ADDR;
    p3t1755Config.oneshotMode   = false;
    P3T1755_Init(&p3t1755Handle, &p3t1755Config);

    uint32_t temp_read_counter = 0;

    while (1)
    {
        /* Check button press with debouncing */
        if (Button_Debounce())
        {
            /* Cycle to next color */
            g_current_led_color = (g_current_led_color + 1) % 4;
            LED_Set_Color(g_current_led_color);
            
            /* Wait for button release */
            while (GPIO_PinRead(BUTTON_GPIO, BUTTON_PIN) == 0)
            {
                SDK_DelayAtLeastUs(10000, CLOCK_GetCoreSysClkFreq());
            }
        }
        
        /* Read temperature every 100 ms */
        temp_read_counter++;
        if (temp_read_counter >= 10)  /* 10ms * 10 = 100ms */
        {
            temp_read_counter = 0;
            
            result = P3T1755_ReadTemperature(&p3t1755Handle, &temperatureSample);
            if (result != kStatus_Success)
            {
            }
            else
            {
                /* Format temperature data */
                PRINTF("%.4f\r\n", temperatureSample);
            }
        }
        
        /* Small delay in main loop for button checking */
        SDK_DelayAtLeastUs(10000, CLOCK_GetCoreSysClkFreq());  /* 10ms interval */
    }
}
