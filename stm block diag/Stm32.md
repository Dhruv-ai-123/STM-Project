```mermaid

graph TD

    %% Hardware Layer

    subgraph Hardware Layer

        DHT[DHT22 Sensor\nTemp & Humidity]

        LDR[LDR Light Sensor]

    end

  

    %% STM32 Black Pill

    subgraph STM32F401 Black Pill MCU

        ADC[ADC1]

        TIM[TIM1\n1MHz Microsecond Delay]

        UART_TX[USART1 TX]

        subgraph The Brain (Core Pipeline)

            VAL[Schema Validator]

            AGG[Data Aggregator]

            ADAPT[Adaptive Controller]

            FRAME[COBS Framer]

            VAL --> AGG

            AGG --> FRAME

            ADAPT -. "Controls Mode" .-> AGG

            ADAPT -. "Controls Mode" .-> FRAME

        end

        DHT -- "Bit-Banging (PB0)" --> TIM

        TIM --> VAL

        LDR -- "Analog Voltage (PA0)" --> ADC

        ADC --> VAL

        FRAME --> UART_TX

    end

  

    %% PC Host Layer

    subgraph PC Host Layer

        CP2102[CP2102 USB-to-Serial]

        PY[Python receiver.py\nCOBS Decode & JSON Mapping]

        DB[(SQLite Database)]

        DASH[Streamlit Dashboard]

        UART_TX -- "115200 Baud" --> CP2102

        CP2102 -- "USB" --> PY

        PY --> DB

        DB --> DASH

    end

```