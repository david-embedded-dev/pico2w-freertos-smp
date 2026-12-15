#include <stdio.h>

#include "FreeRTOS.h"
#include "semphr.h"
#include "task.h"
#include "pico/cyw43_arch.h"
#include "pico/platform.h"
#include "pico/stdlib.h"
#include "pico/stdio.h"
#include "pico/time.h"

#define COUNTER_START_DELAY_MS 2000

static SemaphoreHandle_t uart_mutex;
static uint64_t counter_start_us;

static void blink_task(void *params)
{
    (void) params;

    for (;;)
    {
        cyw43_arch_gpio_put(CYW43_WL_GPIO_LED_PIN, 1);
        vTaskDelay(pdMS_TO_TICKS(50));

        cyw43_arch_gpio_put(CYW43_WL_GPIO_LED_PIN, 0);
        vTaskDelay(pdMS_TO_TICKS(50));
    }
}

static void counter_task(void *params)
{
    (void) params;
    TickType_t last_wake = xTaskGetTickCount();
    uint32_t last_printed_ms = UINT32_MAX;

    for (;;)
    {
        const uint core = get_core_num();
        uint32_t elapsed_ms =
            (uint32_t) ((time_us_64() - counter_start_us) / 1000ULL);

        if ((elapsed_ms != last_printed_ms) &&
            (xSemaphoreTake(uart_mutex, portMAX_DELAY) == pdTRUE))
        {
            elapsed_ms =
                (uint32_t) ((time_us_64() - counter_start_us) / 1000ULL);
            if (elapsed_ms != last_printed_ms)
            {
                printf("c%u:%lu\n",
                       (unsigned) core,
                       (unsigned long) elapsed_ms);
                last_printed_ms = elapsed_ms;
            }
            xSemaphoreGive(uart_mutex);
        }

        vTaskDelayUntil(&last_wake, pdMS_TO_TICKS(1));
    }
}

static void fatal_error(const char *message)
{
    printf("ERROR: %s\n", message);
    for (;;)
    {
        tight_loop_contents();
    }
}

int main(void)
{
    stdio_init_all();

    printf("\n=== FreeRTOS SMP - Raspberry Pi Pico 2 W ===\n");
    printf("FreeRTOS Kernel: %s\n", tskKERNEL_VERSION_NUMBER);

    if (cyw43_arch_init() != 0)
    {
        fatal_error("Failed to initialize CYW43");
    }

    /* Force CYW43 firmware startup now so its version logs precede task logs. */
    cyw43_arch_gpio_put(CYW43_WL_GPIO_LED_PIN, 0);

    printf("FreeRTOS SMP configured.\n");
    sleep_ms(COUNTER_START_DELAY_MS);

    uart_mutex = xSemaphoreCreateMutex();
    if (uart_mutex == NULL)
    {
        fatal_error("Failed to create the UART mutex");
    }

    if (xTaskCreateAffinitySet(blink_task, "blink", 256, NULL, 1,
                               (UBaseType_t) (1U << 0), NULL) != pdPASS)
    {
        fatal_error("Failed to create the blink task");
    }

    if (xTaskCreateAffinitySet(counter_task, "counter0", 1024,
                               NULL, 2,
                               (UBaseType_t) (1U << 0), NULL) != pdPASS)
    {
        fatal_error("Failed to create the core 0 task");
    }

    if (xTaskCreateAffinitySet(counter_task, "counter1", 1024,
                               NULL, 2,
                               (UBaseType_t) (1U << 1), NULL) != pdPASS)
    {
        fatal_error("Failed to create the core 1 task");
    }

    counter_start_us = time_us_64();
    vTaskStartScheduler();

    fatal_error("The FreeRTOS scheduler returned");
    return 1;
}

void vApplicationStackOverflowHook(TaskHandle_t task, char *task_name)
{
    (void) task;
    (void) task_name;

    taskDISABLE_INTERRUPTS();
    for (;;)
    {
        tight_loop_contents();
    }
}
