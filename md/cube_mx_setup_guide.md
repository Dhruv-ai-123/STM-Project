# Phase 2: Hardware Integration (STM32CubeMX & IDE)

This guide takes you through **Priority 1**: getting your 3 existing sensors (DHT22 Temp, DHT22 Hum, LDR) running on the real Black Pill hardware and streaming validated data to the host.

---

## Step 1: Create the Project in STM32CubeMX

1. Open **STM32CubeIDE** (or standalone STM32CubeMX).
2. Start a new project and select your MCU: **STM32F401CCUx** (This is the Black Pill chip).
3. Give it a name like `SensorPipeline` (save it in `d:\DEV\stm32\phase2\firmware`) and ensure the target language is **C**.

---

## Step 2: Configure Peripherals in CubeMX

### 1. System Core (Clock & Debug)
*   **SYS -> Debug:** Set to **Serial Wire** (crucial for ST-Link flashing/debugging).
*   **RCC -> High Speed Clock (HSE):** Set to **Crystal/Ceramic Resonator** (The Black Pill has a 25MHz external crystal).
*   **Clock Configuration Tab:** Type `84` in the HCLK (MHz) box and hit Enter. Let CubeMX automatically resolve the clock multiplexers to run the chip at its max 84MHz speed.

### 2. Connectivity (Host UART)
You need a UART to talk to the CP2102 module to send data back to your PC.
*   **USART1** (or USART2):
    *   Mode: **Asynchronous**
    *   Baud Rate: **115200** (under Parameter Settings)
    *   **NVIC Settings:** Check the box to enable **USART1 global interrupt**. (You will need this later for the host-to-MCU config channel).
    *   *Note the pins it assigned (usually PA9 for TX, PA10 for RX).*

### 3. Analog (LDR)
*   **ADC1:**
    *   Check **IN0** (This maps to pin **PA0**).
    *   Parameter Settings -> Continuous Conversion Mode: **Disable** (We will trigger it manually in our polling loop).
    *   Resolution: **12-bit** (0-4095).

### 4. Timers (For DHT22 bit-banging)
The DHT22 requires microsecond-precise delays (1ms hold, ~40µs reads). `HAL_Delay()` only does milliseconds.
*   **TIM11** (or any basic timer):
    *   Clock Source: **Internal Clock**
    *   Prescaler: `84 - 1` (This divides the 84MHz clock by 84, giving exactly 1 tick per microsecond).
    *   Counter Period: `65535`
    *   Auto-reload preload: **Enable**
    *   *We will write a tiny `delay_us(uint16_t us)` function using this timer.*

### 5. GPIO (DHT22 Data Pin)
*   Click on **PB0** (or any free GPIO pin) on the chip view and select **GPIO_Output**.
*   In the **System Core -> GPIO** menu, click on PB0:
    *   GPIO output level: **High**
    *   GPIO mode: **Output Open Drain** (Important for 1-wire sensors so we don't force it high when the sensor tries to pull it low, though Push-Pull works if you manually flip pin direction in code).
    *   GPIO Pull-up/Pull-down: **No pull-up and no pull-down** (Use a physical 4.7kΩ or 10kΩ resistor on your breadboard).
    *   Maximum output speed: **High**
    *   User Label: `DHT22_DATA`

---

## Step 3: Generate Code & Structure the Project

Click **Project -> Generate Code** (or the gear icon). CubeMX will generate a `Core` folder with `Src` and `Inc`.

### Integrating the "Brain"
You need to copy your tested Phase 1 C files into the new CubeIDE project. Do not modify the auto-generated `main.c` yet.

1.  Inside your CubeIDE project's `Core/Src` directory, create a folder named `Brain`.
2.  Copy these files from `d:\DEV\stm32\phase1\brain\` into `Core/Src/Brain/`:
    *   `sensor_schema.c` / `.h`
    *   `schema_registry.c` / `.h`
    *   `aggregator.c` / `.h`
    *   `framer.c` / `.h`
    *   `crc16.c` / `.h`
    *   `adaptive_controller.c` / `.h`
3.  In STM32CubeIDE, right-click your project -> **Properties** -> **C/C++ General** -> **Paths and Symbols** -> **Includes** tab. Add `Core/Src/Brain` to the include paths so the compiler can find your headers.

---

## Step 4: The Superloop (Inside `main.c`)

CubeMX generates a `main.c` with designated `/* USER CODE BEGIN ... */` sections. **Only write your code inside these sections**, or CubeMX will delete it when you regenerate pins.

Here is the architectural skeleton for your `main.c`:

```c
/* USER CODE BEGIN Includes */
#include "schema_registry.h"
#include "framer.h"
// ... your other brain headers
/* USER CODE END Includes */

/* USER CODE BEGIN 0 */
// 1. Write your microsecond delay function using TIM11
void delay_us(uint16_t us) {
    __HAL_TIM_SET_COUNTER(&htim11, 0);
    while (__HAL_TIM_GET_COUNTER(&htim11) < us);
}

// 2. Write your DHT22 read function (returns struct with Temp/Hum)
// 3. Write your LDR read function (triggers ADC, polls, returns raw int)
/* USER CODE END 0 */

int main(void)
{
  /* MCU Configuration--------------------------------------------------------*/
  HAL_Init();
  SystemClock_Config();
  MX_GPIO_Init();
  MX_USART1_UART_Init();
  MX_ADC1_Init();
  MX_TIM11_Init();

  /* USER CODE BEGIN 2 */
  HAL_TIM_Base_Start(&htim11); // Start the microsecond timer
  registry_init();             // Initialize your brain
  
  // Send Boot Frame
  boot_frame_t boot;
  frame_pack_boot(&boot, 0x1234); // Generate random session ID later
  uint8_t cobs_buf[FRAME_BOOT_COBS_BUF];
  size_t cobs_len;
  cobs_encode((uint8_t*)&boot, sizeof(boot), cobs_buf, sizeof(cobs_buf), &cobs_len);
  HAL_UART_Transmit(&huart1, cobs_buf, cobs_len, HAL_MAX_DELAY);
  
  uint32_t last_dht_read = 0;
  uint16_t seq = 0;
  /* USER CODE END 2 */

  /* Infinite loop */
  /* USER CODE BEGIN WHILE */
  while (1)
  {
      uint32_t now = HAL_GetTick();

      // Poll DHT22 every 2 seconds (sensor hardware limit)
      if (now - last_dht_read >= 2000) {
          last_dht_read = now;
          
          // 1. Call your physical driver function
          // dht_result_t result = read_dht22(); 
          
          // 2. Pass to the Brain
          // schema_validate(registry_get(SCHEMA_ID_DHT22_TEMP), &result.temp, now);
          // schema_validate(registry_get(SCHEMA_ID_DHT22_HUM), &result.hum, now);
          
          // 3. Pack, COBS encode, and HAL_UART_Transmit
      }

      // Poll LDR (e.g., every 100ms)
      // trigger ADC -> read -> schema_validate -> frame -> TX

    /* USER CODE END WHILE */
    /* USER CODE BEGIN 3 */
  }
  /* USER CODE END 3 */
}
```

---

## What you need to do right now:

1. **Open STM32CubeIDE** and follow Steps 1 & 2 to generate the project shell. Save it in `d:\DEV\stm32\phase2\firmware\SensorPipeline`.
2. Do Step 3 (copy the brain files and set the Include path).
3. Build the project (Project -> Build Project). 

**Tell me when it successfully builds.** Don't worry about writing the DHT22/LDR driver logic yet (Step 4) — once you have the project building with the brain code imported, we will write the physical hardware drivers together.
