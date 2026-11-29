
# STM32F446RE IRIG-B Transmitter — Learning Roadmap

**Goal:** Understand how the STM32 generates an IRIG-B DCLS waveform using TIM1 and DMA2.

**Starting point:** Familiar with Arduino programming, relatively new to STM32 development.

---

## 1. Understand the basic STM32 structure

- [ ] What is a peripheral?
- [ ] What is a hardware register?
- [ ] What is the difference between GPIO and a peripheral?
- [ ] What does the STM32 HAL library do?
- [ ] What is the difference between `main.c` and `main.h`?
- [ ] What is the difference between configuring hardware through HAL and directly manipulating registers?

**Arduino comparison:** On Arduino, you might write `pinMode(13, OUTPUT)`. On STM32, HAL performs a similar job, but you can also configure the hardware registers directly.

**Resource:** [STMicroelectronics STM32 documentation](https://www.st.com/en/microcontrollers-microprocessors/stm32-32-bit-arm-cortex-mcus.html)

## 2. Understand clocks and timers

This is one of the most important sections.

- [ ] What is the system clock?
- [ ] What are APB1 and APB2?
- [ ] What is a timer clock?
- [ ] What is a timer prescaler (PSC)?
- [ ] What is the auto-reload register (ARR)?
- [ ] What is the counter register (CNT)?
- [ ] How does PWM work?
- [ ] What is a timer update event?
- [ ] What is the relationship between timer frequency and PWM frequency?

**Arduino comparison:** Think of `millis()` and `analogWrite()`, except STM32 timer hardware can generate very precise signals without the CPU constantly doing work.

**In our project:** TIM1 generates the 10 ms IRIG-B bit periods.

## 3. Understand PWM

- [ ] What is frequency?
- [ ] What is duty cycle?
- [ ] What is PWM Mode 1?
- [ ] What does the CCR1 register do?
- [ ] What is an output compare register?
- [ ] What is a preload register?
- [ ] What happens when the compare value changes?

Our transmitter uses PWM to create the different IRIG-B pulse widths:

| IRIG-B symbol | HIGH duration |
|---|---:|
| Binary 0 | 2 ms |
| Binary 1 | 5 ms |
| Position marker | 8 ms |

The period remains 10 ms.

## 4. Understand DMA (Direct Memory Access)

This is probably the biggest conceptual difference between Arduino programming and what we're doing here.

- [ ] What is SRAM?
- [ ] What is a memory address?
- [ ] What is a peripheral register?
- [ ] What does a DMA transfer actually do?
- [ ] What are peripheral-to-memory and memory-to-peripheral transfers?
- [ ] What is a DMA stream?
- [ ] What is a DMA channel?
- [ ] What does circular mode mean?
- [ ] What is NDTR?
- [ ] What are DMA transfer-complete flags?
- [ ] What is the difference between DMA and CPU-driven transfers?

**Key concept:**

Normally, the CPU would repeatedly tell the timer what pulse width to generate.

With DMA, we give the DMA controller a list of values in memory. The DMA controller transfers those values into the timer's registers automatically.

The CPU can get on with other things.

**In our project:** DMA2 transfers pulse-width values from `irig_dma_buffer` into `TIM1->CCR1`.

## 5. Understand interrupts and polling

- [ ] What is an interrupt?
- [ ] What is an interrupt service routine (ISR)?
- [ ] What is polling?
- [ ] What is a hardware event?
- [ ] What is a DMA transfer-complete interrupt?
- [ ] What is the difference between checking a flag and enabling an interrupt?
- [ ] Why might polling be useful for a simple application?
- [ ] When would interrupts be preferable?

**In our current code:** We poll the DMA status register inside `while(1)`. We aren't using a DMA transfer-complete interrupt.

That's an important distinction.

## 6. Understand the IRIG-B code

Once the above concepts are reasonably familiar, revisit these functions.

| Function | What to understand |
|---|---|
| `IRIG_BuildFrame()` | Converts time into 100 symbols |
| `IRIG_SetField()` | Encodes BCD digits |
| `IRIG_IncrementTime()` | Advances local time |
| `IRIG_PrepareDMABuffer()` | Converts symbols into pulse widths |
| `IRIG_Timer_Init()` | Configures TIM1 |
| `IRIG_DMA_Init()` | Configures DMA2 |
| `IRIG_Init()` | Starts everything |

Try to explain what each function does without looking at its comments.

## 7. Learn to debug STM32 hardware

- [ ] How to set breakpoints.
- [ ] How to use the Expressions window.
- [ ] How to inspect peripheral registers.
- [ ] How to use Live Expressions.
- [ ] How to interpret hexadecimal values.
- [ ] How to use an oscilloscope to verify timer output.
- [ ] How to inspect DMA status flags.
- [ ] How to determine whether a timer is actually running.

Useful registers to inspect:

| Register | Purpose |
|---|---|
| `TIM1->PSC` | Timer prescaler |
| `TIM1->ARR` | Timer period |
| `TIM1->CNT` | Current counter |
| `TIM1->CCR1` | PWM pulse width |
| `DMA2_Stream5->NDTR` | Remaining DMA transfers |
| `DMA2->HISR` | DMA status flags |

---

# Suggested learning resources

### 1. Mastering STM32 — Carmine Noviello

An excellent book for understanding STM32 architecture and peripherals.

### 2. STM32F446RE reference documentation

The reference manual (RM0390) is your hardware bible.

[STM32F446RE documentation](https://www.st.com/en/microcontrollers-microprocessors/stm32f446re.html)

### 3. FastBit Embedded Brain Academy

Useful practical courses covering timers, interrupts and DMA.

[FastBit course catalogue](https://www.udemy.com/user/kiran-nayak/)

---

# Practical exercises

Don't just read. Experiment!

- [ ] Change the IRIG-B zero pulse from 2 ms to 3 ms. Change `IRIG_ZERO_WIDTH` and observe PA8.
- [ ] Change the timer prescaler. Calculate the resulting timer frequency before downloading.
- [ ] Watch `TIM1->CNT` increase. Observe how the hardware counter runs independently of your while loop.
- [ ] Watch `DMA2_Stream5->NDTR` decrease. See the DMA controller consume the buffer.
- [ ] Change the DMA buffer to a repeating test pattern. Observe how different compare values change the waveform.
- [ ] Explain the complete signal chain: how a time value eventually becomes a voltage on PA8.

---

# The ultimate objective

Understand this complete signal chain:

**Time data → IRIG-B bits → DMA buffer → TIM1 → PA8**

If you understand how information travels through these five stages, you'll understand the fundamental architecture of our transmitter.

The goal isn't simply to get the code working. It's to eventually be able to design, write, debug and modify the transmitter yourself.

**Take your time. Experiment. Break things. Fix them. That's how you learn embedded development.**
