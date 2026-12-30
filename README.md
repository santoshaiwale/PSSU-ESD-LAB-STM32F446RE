# PSSU-ESD-LAB-STM32F446RE

## Project 11: TinyML Gesture Recognition on STM32F446RE

### Aim

Recognize four motion gestures from MPU6500 accelerometer data using an Edge Impulse model running locally on the STM32 NUCLEO-F446RE.

### Objective

Acquire labeled three-axis acceleration windows, run embedded feature extraction and INT8 classification, then report the predicted gesture and class scores over UART. Inference is intended to run on-device without cloud access.

Supported classes:

- Idle
- Snake
- Up-Down
- Wave

### Hardware and Software

- STM32 NUCLEO-F446RE, STM32F446RETx, Cortex-M4F
- MPU6500 accelerometer/gyroscope breakout; this model uses accelerometer XYZ only
- STM32CubeIDE and STM32CubeMX with STM32CubeF4 support
- Edge Impulse Studio and a compatible C++ deployment package
- ST-LINK Virtual COM Port and a serial terminal

The F446RE provides 512 KB Flash and 128 KB SRAM. Confirm the final linked image and runtime peak RAM on the actual build before claiming the model fits; the earlier H563 measurements are not F446 measurements.

### Connections

| NUCLEO-F446RE signal | MPU6500 breakout | Purpose |
|---|---|---|
| PB6 | SCL | I2C1 clock |
| PB7 | SDA | I2C1 data |
| GND | GND | Common ground |
| 3.3 V, only if supported | VCC | Sensor/breakout supply |
| GND | AD0 | Select I2C address `0x68` |
| 3.3 V, if exposed | `nCS` / CS | Keep high for I2C mode |

Check the exact breakout documentation before powering it. Breakouts differ in regulator and level shifting; do not assume every module accepts 3.3 V or 5 V. SDA/SCL need safe pull-ups if the module does not already provide them. Address `0x69` is selected when AD0 is high; the current firmware expects `0x68`.

USART2 is configured for the board's ST-LINK Virtual COM connection:

| MCU pin | USART2 function |
|---|---|
| PA2 | TX |
| PA3 | RX |

Use the NUCLEO board's ST-LINK USB connection; terminal settings are **115200 baud, 8 data bits, no parity, 1 stop bit, no flow control**.

### Firmware Configuration

The `.ioc` currently enables:

- I2C1 on PB6/PB7 at 100 kHz
- USART2 on PA2/PA3 at 115200 8-N-1
- GPIO for the onboard LD2 and B1 button
- HSI/PLL system clock configured to 84 MHz

The ADC, SPI, FreeRTOS, DMA, and a hardware sampling timer are not enabled in this TinyML project. Sampling uses `HAL_GetTick()` and blocking I2C reads.

### Firmware Structure

```text
SmartEdgeIO_TinyML_F446RE/
	Core/Src/main.c                 MPU6500 setup, sampling, inference loop
	MachineLearning/gesture_ai.h    C-compatible inference API and data types
	MachineLearning/gesture_ai.cpp  C++ adapter for Edge Impulse classifier
	Middlewares/Third_Party/...     Local Edge Impulse SDK/model package
```

`main.c` keeps application code in CubeMX `USER CODE` sections. The C++ adapter exposes `GestureAI_Init()` and `GestureAI_Run()` through C linkage so the generated C `main.c` can call it.

### Data and Inference Flow

1. Read MPU6500 `WHO_AM_I` register `0x75` at I2C address `0x68`; expected value is `0x70`.
2. Wake the sensor and configure accelerometer range to ±2 g; gyroscope axes are disabled.
3. Read signed X/Y/Z values from registers starting at `0x3B`.
4. Convert each axis from 16384 counts/g to m/s² using `9.80665 / 16384`.
5. Collect 125 XYZ frames at 16 ms intervals: 375 interleaved float values per window.
6. Call `GestureAI_Run()` for Edge Impulse preprocessing and classification.
7. Print the best label, confidence, and four class scores over USART2.

Each window is collected before inference. Sampling pauses during inference and serial reporting; a failed I2C read or missed sampling deadline discards that window. The acquisition is therefore not continuous and does not implement the training window's 200 ms stride.

### Expected Serial Output

Sensor startup:

```text
MPU6500 0x68: WHO_AM_I=0x70 PASS
TinyML F446RE ready; sampling at 62.5 Hz
```

Example inference format (illustrative values):

```text
Gesture: wave (91.2%) | idle=1.0% snake=3.4% updown=4.4% wave=91.2%
```

Predictions and scores depend on sensor orientation, mounting, motion, units, and similarity to training data. Confidence is not the same as measured accuracy. The application uses a provisional 70% threshold to prefix low-confidence results with `uncertain`; it is not a guarantee of correctness. There is no explicit unknown-gesture/anomaly class.

### Model and Dataset

The model is based on Edge Impulse's Continuous Motion Recognition time-series dataset:

- Three accelerometer channels: accX, accY, accZ
- 62.5 Hz sampling rate
- 2,000 ms window (125 frames)
- Spectral Analysis processing block
- Four-class neural-network classifier, quantized INT8
- Reported dataset test accuracy: 99.83% for both Float32 and INT8

Those accuracy figures describe the dataset evaluation only; they do **not** establish live accuracy on the F446RE/MPU6500 hardware. Confirm the training data's physical units, axis order, and orientation match the firmware mapping.

### Edge Impulse Package and License

The generated Edge Impulse SDK/model deployment bundle is excluded from this public repository. Its generated license states that an eligible active Edge Impulse subscription is required for use. If authorized, export the compatible C++ library/package and place it at:

```text
SmartEdgeIO_TinyML_F446RE/Middlewares/Third_Party/EdgeImpulse_Motion_Classification_-_Continuo_MachineLearning/
```

Review the package's license and subscription terms. The F446 project must compile the F446-compatible exported sources, not the H563-specific Cube.MX CMSIS-Pack or board startup/HAL files.

### Build and Test

1. Open `SmartEdgeIO_TinyML_F446RE.ioc` in STM32CubeIDE and confirm the target is NUCLEO-F446RE / STM32F446RETx.
2. Confirm I2C1 PB6/PB7 and USART2 PA2/PA3 match the project and physical wiring.
3. Ensure the authorized Edge Impulse package is present at the path above.
4. Refresh the project, select Debug, and build. Check `.map`/size output for Flash/RAM usage.
5. Connect the NUCLEO board's ST-LINK USB and open the VCP terminal at 115200 8-N-1.
6. Reset the board and verify the WHO_AM_I startup check.
7. Perform each gesture continuously for at least one full two-second window; allow additional time for inference and UART output.
8. Record predicted and expected labels over repeated trials; calculate a confusion matrix and measure inference time on the F446RE.

### Current Port Status and Limitations

- F446RE CubeIDE project and MPU6500/inference integration source are present.
- Hardware build, flash, inference, and live accuracy on F446RE still require user validation.
- H563 timing, memory, and accuracy measurements must not be presented as F446RE results.
- If a window is discarded, check I2C wiring, run-time load, breakpoints, and the 16 ms deadline.
- For final real-time claims, measure sampling jitter, inference latency, RAM/Flash use, and gaps between windows on the target.
