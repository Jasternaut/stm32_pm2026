#include <stdint.h>
#include <stm32f10x.h>

#define LED_PIN (1U << 13U)

#define OLED_WIDTH 128U
#define OLED_HEIGHT 64U
#define OLED_BUFFER_SIZE (OLED_WIDTH * OLED_HEIGHT / 8U)
#define OLED_CS_PIN (1U << 4U)
#define OLED_DC_PIN (1U << 3U)
#define OLED_RESET_PIN (1U << 2U)

static uint8_t oled_buffer[OLED_BUFFER_SIZE];
static uint8_t displayed_digit = 0U;

static const uint8_t digit_font[10U][7U] = {
	{0x1FU, 0x11U, 0x11U, 0x11U, 0x11U, 0x11U, 0x1FU},
	{0x04U, 0x0CU, 0x04U, 0x04U, 0x04U, 0x04U, 0x1FU},
	{0x1FU, 0x01U, 0x01U, 0x1FU, 0x10U, 0x10U, 0x1FU},
	{0x1FU, 0x01U, 0x01U, 0x1FU, 0x01U, 0x01U, 0x1FU},
	{0x11U, 0x11U, 0x11U, 0x1FU, 0x01U, 0x01U, 0x01U},
	{0x1FU, 0x10U, 0x10U, 0x1FU, 0x01U, 0x01U, 0x1FU},
	{0x1FU, 0x10U, 0x10U, 0x1FU, 0x11U, 0x11U, 0x1FU},
	{0x1FU, 0x01U, 0x02U, 0x04U, 0x08U, 0x08U, 0x08U},
	{0x1FU, 0x11U, 0x11U, 0x1FU, 0x11U, 0x11U, 0x1FU},
	{0x1FU, 0x11U, 0x11U, 0x1FU, 0x01U, 0x01U, 0x1FU}
};

void delay(uint32_t ticks) {
	for (int i=0; i<ticks; i++) {
		__NOP();
	}
}

static void spi1_write(uint8_t value) {
	while ((SPI1->SR & SPI_SR_TXE) == 0U) {
	}
	SPI1->DR = value;
	while ((SPI1->SR & SPI_SR_TXE) == 0U) {
	}
	while ((SPI1->SR & SPI_SR_BSY) != 0U) {
	}
	(void)SPI1->DR;
	(void)SPI1->SR;
}

static void ssd1306_write_commands(const uint8_t *commands, uint32_t length) {
	GPIOA->ODR &= ~OLED_CS_PIN;
	GPIOA->ODR &= ~OLED_DC_PIN;
	for (uint32_t i = 0U; i < length; i++) {
		spi1_write(commands[i]);
	}
	GPIOA->ODR |= OLED_CS_PIN;
}

static void ssd1306_write_data(const uint8_t *data, uint32_t length) {
	GPIOA->ODR &= ~OLED_CS_PIN;
	GPIOA->ODR |= OLED_DC_PIN;
	for (uint32_t i = 0U; i < length; i++) {
		spi1_write(data[i]);
	}
	GPIOA->ODR |= OLED_CS_PIN;
}

static void ssd1306_set_pixel(uint8_t x, uint8_t y) {
	if ((x < OLED_WIDTH) && (y < OLED_HEIGHT)) {
		const uint32_t index = ((uint32_t)y / 8U) * OLED_WIDTH + x;
		oled_buffer[index] |= (uint8_t)(1U << (y & 7U));
	}
}

static void ssd1306_draw_digit(uint8_t digit) {
	for (uint32_t i = 0U; i < OLED_BUFFER_SIZE; i++) {
		oled_buffer[i] = 0U;
	}

	if (digit > 9U) {
		digit = 0U;
	}

	for (uint8_t row = 0U; row < 7U; row++) {
		for (uint8_t column = 0U; column < 5U; column++) {
			if ((digit_font[digit][row] & (uint8_t)(1U << (4U - column))) != 0U) {
				for (uint8_t sy = 0U; sy < 5U; sy++) {
					for (uint8_t sx = 0U; sx < 5U; sx++) {
						ssd1306_set_pixel(
							(uint8_t)(51U + column * 5U + sx),
							(uint8_t)(14U + row * 5U + sy));
					}
				}
			}
		}
	}
}

static void ssd1306_update(void) {
	static const uint8_t address_window[] = {
		0x21U, 0x00U, OLED_WIDTH - 1U,
		0x22U, 0x00U, OLED_HEIGHT / 8U - 1U
	};
	ssd1306_write_commands(address_window, sizeof(address_window));
	ssd1306_write_data(oled_buffer, sizeof(oled_buffer));
}

static void ssd1306_init(void) {
	static const uint8_t init_commands[] = {
		0xAEU,             // Display off
		0xD5U, 0x80U,       // Clock divide ratio
		0xA8U, 0x3FU,       // Multiplex ratio: 1/64
		0xD3U, 0x00U,       // Display offset
		0x40U,              // Start line
		0x8DU, 0x14U,       // Enable charge pump
		0x20U, 0x00U,       // Horizontal addressing mode
		0xA1U,              // Segment remap
		0xC8U,              // COM scan direction
		0xDAU, 0x12U,       // COM pin configuration
		0x81U, 0x7FU,       // Contrast
		0xD9U, 0xF1U,       // Pre-charge period
		0xDBU, 0x40U,       // VCOMH deselect level
		0xA4U,              // Use RAM contents
		0xA6U,              // Normal display
		0x2EU,              // Disable scrolling
		0xAFU               // Display on
	};

	GPIOA->ODR |= OLED_RESET_PIN;
	delay(100000U);
	GPIOA->ODR &= ~OLED_RESET_PIN;
	delay(100000U);
	GPIOA->ODR |= OLED_RESET_PIN;
	delay(100000U);

	ssd1306_write_commands(init_commands, sizeof(init_commands));
}

static void spi1_init(void) {
	RCC->APB2ENR |= RCC_APB2ENR_AFIOEN | RCC_APB2ENR_IOPAEN | RCC_APB2ENR_SPI1EN;
	AFIO->MAPR &= ~AFIO_MAPR_SPI1_REMAP;

	GPIOA->ODR |= OLED_CS_PIN | OLED_RESET_PIN;
	GPIOA->ODR &= ~OLED_DC_PIN;
	GPIOA->CRL &= ~(GPIO_CRL_MODE2 | GPIO_CRL_CNF2 |
		GPIO_CRL_MODE3 | GPIO_CRL_CNF3 |
		GPIO_CRL_MODE4 | GPIO_CRL_CNF4 |
		GPIO_CRL_MODE5 | GPIO_CRL_CNF5 |
		GPIO_CRL_MODE7 | GPIO_CRL_CNF7);
	GPIOA->CRL |= GPIO_CRL_MODE2_1 | GPIO_CRL_MODE3_1 | GPIO_CRL_MODE4_1 |
		GPIO_CRL_MODE5_0 | GPIO_CRL_CNF5_1 |
		GPIO_CRL_MODE7_0 | GPIO_CRL_CNF7_1;

	SPI1->CR1 = SPI_CR1_MSTR | SPI_CR1_SSM | SPI_CR1_SSI | SPI_CR1_BR_1;
	SPI1->CR2 = 0U;
	SPI1->CR1 |= SPI_CR1_SPE;
}

static void tim2_init(void) {
	RCC->APB1ENR |= RCC_APB1ENR_TIM2EN;
	TIM2->CR1 = 0U;
	TIM2->PSC = 7199U;
	TIM2->ARR = 9999U;
	TIM2->EGR = TIM_EGR_UG;
	TIM2->SR &= ~TIM_SR_UIF;
	TIM2->CR1 |= TIM_CR1_CEN;
}

int __attribute((noreturn)) main(void) {
	RCC->APB2ENR |= RCC_APB2ENR_IOPCEN;
	spi1_init();

	// PC13 push-pull output.
	GPIOC->CRH &= ~(GPIO_CRH_MODE13 | GPIO_CRH_CNF13);
	GPIOC->CRH |= GPIO_CRH_MODE13_0;

	ssd1306_init();
	ssd1306_draw_digit(displayed_digit);
	ssd1306_update();
	tim2_init();

	while (1) {
		if ((TIM2->SR & TIM_SR_UIF) != 0U) {
			TIM2->SR &= ~TIM_SR_UIF;
			displayed_digit = (displayed_digit == 9U) ? 0U : (uint8_t)(displayed_digit + 1U);
			ssd1306_draw_digit(displayed_digit);
			ssd1306_update();
		}
	}
}
