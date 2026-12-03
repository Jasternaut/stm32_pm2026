#include <stdint.h>
#include <stm32f10x.h>

#define BUTTON_PIN (1U << 0U)
#define LED_PIN (1U << 13U)
#define BUTTON_POLL_TICKS 10000U
#define BUTTON_DEBOUNCE_SAMPLES 20U
#define BLINK_SLOW_TICKS 8000000U
#define BLINK_FAST_TICKS 2000000U

void delay(uint32_t ticks) {
	for (int i=0; i<ticks; i++) {
		__NOP();
	}
}

static void update_button(uint32_t *blink_delay) {
	static uint8_t stable_state = 0U;
	static uint8_t candidate_state = 0U;
	static uint32_t stable_samples = 0U;
	const uint8_t raw_state = (GPIOA->IDR & BUTTON_PIN) != 0U;

	if (raw_state != candidate_state) {
		candidate_state = raw_state;
		stable_samples = 0U;
	} else if (candidate_state != stable_state) {
		stable_samples++;
		if (stable_samples >= BUTTON_DEBOUNCE_SAMPLES) {
			stable_state = candidate_state;
			stable_samples = 0U;
			if (stable_state != 0U) {
				*blink_delay = (*blink_delay == BLINK_SLOW_TICKS)
					? BLINK_FAST_TICKS
					: BLINK_SLOW_TICKS;
			}
		}
	}
}

static void wait_with_button(uint32_t ticks, uint32_t *blink_delay) {
	while (ticks > 0U) {
		const uint32_t step = (ticks < BUTTON_POLL_TICKS)
			? ticks
			: BUTTON_POLL_TICKS;
		delay(step);
		ticks -= step;
		update_button(blink_delay);
	}
}

int __attribute((noreturn)) main(void) {
	uint32_t blink_delay = BLINK_SLOW_TICKS;

	RCC->APB2ENR |= RCC_APB2ENR_IOPAEN | RCC_APB2ENR_IOPCEN;

	// PA0 input with pull-down; the button is active high.
	GPIOA->ODR &= ~BUTTON_PIN;
	GPIOA->CRL &= ~(GPIO_CRL_MODE0 | GPIO_CRL_CNF0);
	GPIOA->CRL |= GPIO_CRL_CNF0_1;

	// PC13 push-pull output.
	GPIOC->CRH &= ~(GPIO_CRH_MODE13 | GPIO_CRH_CNF13);
	GPIOC->CRH |= GPIO_CRH_MODE13_0;

    while (1) {
	    GPIOC->ODR &= ~LED_PIN;
		wait_with_button(blink_delay, &blink_delay);
	    GPIOC->ODR |= LED_PIN;
		wait_with_button(blink_delay / 3U, &blink_delay);
    }
}
