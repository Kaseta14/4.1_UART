#include <stdio.h>
#include <string.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "driver/uart.h"
#include "led_strip.h" // Бібліотека для адресного світлодіода WS2812
#include "esp_log.h"

#define UART_NUM       UART_NUM_2
#define TXD_PIN        17
#define RXD_PIN        16
#define BUF_SIZE       1024

// Пін адресного світлодіода на більшості плат ESP32-S3 (зазвичай 48)
#define LED_STRIP_PIN  48

// Глобальна змінна (хендл) для керування стрічкою/світлодіодом
led_strip_handle_t led_strip;

void configure_led(void)
{
    // Налаштування фізичного підключення світлодіода
    // (Поля led_pixel_format та led_model видалено для сумісності з вашою версією компонента)
    led_strip_config_t strip_config = {
        .strip_gpio_num = LED_STRIP_PIN,
        .max_leds = 1, // У нас на платі лише один світлодіод
    };

    // Налаштування генератора сигналів (RMT)
    led_strip_rmt_config_t rmt_config = {
        .resolution_hz = 10 * 1000 * 1000, // 10 МГц
    };

    // Ініціалізація світлодіода
    ESP_ERROR_CHECK(led_strip_new_rmt_device(&strip_config, &rmt_config, &led_strip));
    
    // Вимикаємо світлодіод при старті (щоб не світився випадковим кольором)
    led_strip_clear(led_strip);
}

void app_main(void)
{
    // 1. Ініціалізуємо адресний RGB-світлодіод
    configure_led();

    // 2. Ініціалізуємо UART
    uart_config_t uart_config = {
        .baud_rate = 115200,
        .data_bits = UART_DATA_8_BITS,
        .parity    = UART_PARITY_DISABLE,
        .stop_bits = UART_STOP_BITS_1,
        .flow_ctrl = UART_HW_FLOWCTRL_DISABLE
    };
    
    // Встановлюємо драйвер та піни
    uart_driver_install(UART_NUM, BUF_SIZE, 0, 0, NULL, 0);
    uart_param_config(UART_NUM, &uart_config);
    uart_set_pin(UART_NUM, TXD_PIN, RXD_PIN, UART_PIN_NO_CHANGE, UART_PIN_NO_CHANGE);

    char rx_buf[32];
    uint8_t byte_in;
    int idx = 0;

    printf("ESP32-S3 is ready to receive commands on UART2 (TX:17, RX:16)...\n");

    while (1) {
        // Читаємо 1 байт з таймаутом portMAX_DELAY (чекаємо вічно)
        int len = uart_read_bytes(UART_NUM, &byte_in, 1, portMAX_DELAY);
        
        if (len > 0) {
            // Ігноруємо символ \r (Carriage Return), щоб strcmp працював коректно
            if (byte_in == '\r') {
                continue;
            }

            // Якщо прийшов символ кінця рядка \n АБО буфер заповнений
            if (byte_in == '\n' || idx >= 31) {
                rx_buf[idx] = '\0'; // Закриваємо рядок нуль-термінатором
                idx = 0;            // Скидаємо індекс для прийому наступної команди

                // Перевіряємо, яка команда надійшла
                if (strcmp(rx_buf, "LED_ON") == 0) {
                    
                    // Встановлюємо колір (R, G, B). Зараз це чистий зелений (0, 255, 0)
                    led_strip_set_pixel(led_strip, 0, 0, 255, 0);
                    // Оновлюємо стан, щоб виштовхнути дані на світлодіод
                    led_strip_refresh(led_strip);
                    
                    // Відправляємо підтвердження назад
                    uart_write_bytes(UART_NUM, "ACK_ON\n", 7);
                    printf("Command executed: LED ON (Green)\n");
                    
                } 
                else if (strcmp(rx_buf, "LED_OFF") == 0) {
                    
                    // Вимикаємо світлодіод
                    led_strip_clear(led_strip);
                    
                    // Відправляємо підтвердження назад
                    uart_write_bytes(UART_NUM, "ACK_OFF\n", 8);
                    printf("Command executed: LED OFF\n");
                    
                }
            } else {
                // Якщо це не \n, записуємо символ у буфер і збільшуємо індекс
                rx_buf[idx++] = byte_in;
            }
        }
    }
}