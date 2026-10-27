/* Test shim standing in for the STM32 HAL so the LXR sound engine compiles for a semihosted Cortex-A9 under qemu.
 * Only what the DSP and MIDI-parser sources reference. */
#ifndef LXR_TEST_SHIM_HAL_H
#define LXR_TEST_SHIM_HAL_H
#include <stddef.h>
#include <stdint.h>
#include <string.h>
typedef enum { HAL_OK = 0, HAL_ERROR } HAL_StatusTypeDef;
typedef struct {
	int dummy;
} RNG_HandleTypeDef;
typedef struct {
	int dummy;
} UART_HandleTypeDef;
typedef struct {
	int dummy;
} I2S_HandleTypeDef;
typedef struct {
	int dummy;
} TIM_HandleTypeDef;
typedef struct {
	int dummy;
} ADC_HandleTypeDef;
typedef struct {
	int dummy;
} SPI_HandleTypeDef;
typedef struct {
	int dummy;
} DMA_HandleTypeDef;
typedef struct {
	int dummy;
} GPIO_TypeDef;
typedef struct {
	int dummy;
} PCD_HandleTypeDef;
typedef union {
	struct {
		uint32_t _r : 27;
		uint32_t Q : 1;
		uint32_t V : 1;
		uint32_t C : 1;
		uint32_t Z : 1;
		uint32_t N : 1;
	} b;
	uint32_t w;
} APSR_Type;
extern RNG_HandleTypeDef hrng;
uint32_t HAL_RNG_GetRandomNumber(RNG_HandleTypeDef* h);
#define I2S_AUDIOFREQ_44K 44100U
#define GPIO_PIN_SET 1
#define GPIO_PIN_RESET 0
static inline uint32_t __CLZ(uint32_t v) {
	return v ? (uint32_t)__builtin_clz(v) : 32u;
}
static inline int32_t lxr_sat16(int32_t x) {
	return x > 32767 ? 32767 : (x < -32768 ? -32768 : x);
}
static inline uint32_t __QADD16(uint32_t a, uint32_t b) {
	int32_t lo = lxr_sat16((int16_t)(a & 0xffff) + (int16_t)(b & 0xffff));
	int32_t hi = lxr_sat16((int16_t)(a >> 16) + (int16_t)(b >> 16));
	return ((uint32_t)hi << 16) | ((uint32_t)lo & 0xffff);
}
static inline uint32_t __QSUB16(uint32_t a, uint32_t b) {
	int32_t lo = lxr_sat16((int16_t)(a & 0xffff) - (int16_t)(b & 0xffff));
	int32_t hi = lxr_sat16((int16_t)(a >> 16) - (int16_t)(b >> 16));
	return ((uint32_t)hi << 16) | ((uint32_t)lo & 0xffff);
}
#define __SSAT(x, n) lxr_sat16((int32_t)(x))
#define __PKHBT(a, b, s) ((((uint32_t)(a)) & 0xffff) | (((uint32_t)(b)) << (s)))
static inline uint32_t __get_APSR(void) {
	return 0;
}
#endif
