/* Blink Example

   This example code is in the Public Domain (or CC0 licensed, at your option.)

   Unless required by applicable law or agreed to in writing, this
   software is distributed on an "AS IS" BASIS, WITHOUT WARRANTIES OR
   CONDITIONS OF ANY KIND, either express or implied.
*/
#include <stdio.h>
#include "driver/gpio.h"
#include "esp_event.h"
#include "esp_log.h"
#include "esp_wifi.h"
#include "nvs_flash.h"
#include "mqtt_client.h"
#include "esp_timer.h"


#define TRIG_PIN GPIO_NUM_5
#define ECHO_PIN GPIO_NUM_18

#define WIFI_SSID "WIFISSID"
#define WIFI_PASS "WIFIPASS"

#define MQTT_BROKER_URI "mqtt://192.168.1.1:1883"
#define MQTT_TOPIC_DISTANCE "ultrasonic/data"
#define MQTT_CLIENT_ID "esp32_ultrasonic"

static const char *TAG = "ULTRASONIC_MQTT";
static bool wifi_connected = false;
static bool mqtt_connected = false;

static esp_mqtt_client_handle_t mqtt_client = NULL;

static void mqtt_event_handler(void *handler_args, esp_event_base_t base,
                               int32_t event_id, void *event_data)
{
    esp_mqtt_event_handle_t event = (esp_mqtt_event_handle_t)event_data;

    switch ((esp_mqtt_event_id_t)event_id)
    {
    case MQTT_EVENT_CONNECTED:
        ESP_LOGI(TAG, "🔗 MQTT connected!");
        mqtt_connected = true;

        // Subscribe to a topic (optional, for receiving commands)
        //esp_mqtt_client_subscribe(mqtt_client, MQTT_TOPIC_SUBSCRIBE, 0);
        break;

    case MQTT_EVENT_DISCONNECTED:
        ESP_LOGI(TAG, "❌ MQTT disconnected");
        mqtt_connected = false;
        break;

    case MQTT_EVENT_SUBSCRIBED:
        ESP_LOGI(TAG, "📬 Subscribed to topic, msg_id=%d", event->msg_id);
        break;

    case MQTT_EVENT_UNSUBSCRIBED:
        ESP_LOGI(TAG, "📭 Unsubscribed from topic, msg_id=%d", event->msg_id);
        break;

    case MQTT_EVENT_PUBLISHED:
        ESP_LOGI(TAG, "📤 Message published, msg_id=%d", event->msg_id);
        break;

    case MQTT_EVENT_DATA:
        ESP_LOGI(TAG, "📨 Data received:");
        ESP_LOGI(TAG, "   TOPIC: %.*s", event->topic_len, event->topic);
        ESP_LOGI(TAG, "   DATA: %.*s", event->data_len, event->data);
        break;

    case MQTT_EVENT_ERROR:
        ESP_LOGE(TAG, "⚠️ MQTT error");
        if (event->error_handle->error_type == MQTT_ERROR_TYPE_TCP_TRANSPORT)
        {
            ESP_LOGE(TAG, "TCP transport error");
        }
        break;

    default:
        ESP_LOGI(TAG, "MQTT event: %d", event->event_id);
        break;
    }
}

void mqtt_init(void)
{
    esp_mqtt_client_config_t mqtt_cfg = {
        .broker.address.uri = MQTT_BROKER_URI,
        .credentials.client_id = MQTT_CLIENT_ID};

    ESP_LOGI(TAG, "Connecting to MQTT broker: %s", MQTT_BROKER_URI);
    mqtt_client = esp_mqtt_client_init(&mqtt_cfg);
    esp_mqtt_client_register_event(mqtt_client, ESP_EVENT_ANY_ID, mqtt_event_handler, NULL);
    esp_mqtt_client_start(mqtt_client);
}

static void wifi_event_handler(void *arg, esp_event_base_t event_base,
                               int32_t event_id, void *event_data)
{
    if (event_base == WIFI_EVENT && event_id == WIFI_EVENT_STA_START)
    {
        esp_wifi_connect();
    }
    else if (event_base == WIFI_EVENT && event_id == WIFI_EVENT_STA_DISCONNECTED)
    {
        ESP_LOGI(TAG, "WiFi disconnected, retrying...");
        wifi_connected = false;
        esp_wifi_connect();
    }
    else if (event_base == IP_EVENT && event_id == IP_EVENT_STA_GOT_IP)
    {
        ip_event_got_ip_t *event = (ip_event_got_ip_t *)event_data;
        ESP_LOGI(TAG, "✅ WiFi connected! IP: " IPSTR, IP2STR(&event->ip_info.ip));
        wifi_connected = true;
    }
}

void wifi_init(void)
{
    ESP_ERROR_CHECK(esp_netif_init());
    ESP_ERROR_CHECK(esp_event_loop_create_default());

    esp_netif_create_default_wifi_sta();

    wifi_init_config_t cfg = WIFI_INIT_CONFIG_DEFAULT();

    ESP_ERROR_CHECK(esp_wifi_init(&cfg));

    esp_event_handler_instance_t instance_any_id;
    esp_event_handler_instance_t instance_got_ip;
    ESP_ERROR_CHECK(esp_event_handler_instance_register(WIFI_EVENT,
                                                        ESP_EVENT_ANY_ID,
                                                        &wifi_event_handler,
                                                        NULL,
                                                        &instance_any_id));
    ESP_ERROR_CHECK(esp_event_handler_instance_register(IP_EVENT,
                                                        IP_EVENT_STA_GOT_IP,
                                                        &wifi_event_handler,
                                                        NULL,
                                                        &instance_got_ip));

    wifi_config_t wifi_config = {
        .sta = {
            .ssid = WIFI_SSID,
            .password = WIFI_PASS,
        },
    };
    ESP_ERROR_CHECK(esp_wifi_set_mode(WIFI_MODE_STA));
    ESP_ERROR_CHECK(esp_wifi_set_config(WIFI_IF_STA, &wifi_config));
    ESP_ERROR_CHECK(esp_wifi_start());

    ESP_LOGI(TAG, "Connecting to WiFi: %s", WIFI_SSID);
}

// Ultrasonic sensor
void ultrasonic_init(void)
{
    gpio_reset_pin(TRIG_PIN);
    gpio_set_direction(TRIG_PIN, GPIO_MODE_OUTPUT);
    gpio_set_level(TRIG_PIN, 0);

    gpio_reset_pin(ECHO_PIN);
    gpio_set_direction(ECHO_PIN, GPIO_MODE_INPUT);
}

float ultrasonic_get_distance(void)
{
    gpio_set_level(TRIG_PIN, 0);
    esp_rom_delay_us(2);
    gpio_set_level(TRIG_PIN, 1);
    esp_rom_delay_us(10);
    gpio_set_level(TRIG_PIN, 0);

    int timeout = 0;
    while (gpio_get_level(ECHO_PIN) == 0)
    {
        esp_rom_delay_us(1);
        timeout++;
        if (timeout > 30000)
            return -1;
    }

    int64_t start_time = esp_timer_get_time();

    timeout = 0;
    while (gpio_get_level(ECHO_PIN) == 1)
    {
        esp_rom_delay_us(1);
        timeout++;
        if (timeout > 30000)
            return -1;
    }

    int64_t end_time = esp_timer_get_time();
    float duration = (float)(end_time - start_time);
    float distance = (duration * 0.0343) / 2.0;

    return distance;
}

void send_distance_task(void *pvParameters)
{
    char json_buffer[128];

    while (1)
    {
        if (wifi_connected && mqtt_connected)
        {
            float distance = ultrasonic_get_distance();

            if (distance > 0 && distance < 400)
            {
                // Create JSON with distance
                snprintf(json_buffer, sizeof(json_buffer),
                         "{\"sensor\":\"ultrasonic\",\"distance\":%.2f,\"unit\":\"cm\"}",
                         distance);

                // Publish MQTT message
                int msg_id = esp_mqtt_client_publish(mqtt_client,
                                                     MQTT_TOPIC_DISTANCE,
                                                     json_buffer,
                                                     0,  // len = 0 para usar strlen
                                                     1,  // QoS 1
                                                     0); // retain = 0

                if (msg_id >= 0)
                {
                    ESP_LOGI(TAG, "📤 Published: %s (msg_id=%d)", json_buffer, msg_id);
                }
                else
                {
                    ESP_LOGE(TAG, "❌ Error publishing message");
                }
            }
            else
            {
                ESP_LOGW(TAG, "⚠️ Distance out of range");
            }
        }
        else
        {
            if (!wifi_connected)
            {
                ESP_LOGW(TAG, "⏳ Waiting for WiFi connection...");
            }
            else if (!mqtt_connected)
            {
                ESP_LOGW(TAG, "⏳ Waiting for MQTT connection...");
            }
        }

        vTaskDelay(pdMS_TO_TICKS(500)); // Send every 500ms
    }
}

void app_main(void)
{

    ESP_LOGI(TAG, "Initiating System");

    // Initialize NVS
    esp_err_t ret = nvs_flash_init();
    if (ret == ESP_ERR_NVS_NO_FREE_PAGES || ret == ESP_ERR_NVS_NEW_VERSION_FOUND)
    {
        ESP_ERROR_CHECK(nvs_flash_erase());
        ret = nvs_flash_init();
    }
    ESP_ERROR_CHECK(ret);

    // Initialize sensor
    ESP_LOGI(TAG, "🔧 Ultrasonic initializing...");
    ultrasonic_init();

    ESP_LOGI(TAG, "WIFI CONNECTING...");
    wifi_init();

    while (!wifi_connected)
    {
        vTaskDelay(pdMS_TO_TICKS(100));
    }

    // Initialize MQTT
    ESP_LOGI(TAG, "🔌 Initializing MQTT...");
    mqtt_init();

    xTaskCreate(send_distance_task, "send_distance", 4096, NULL,5,NULL);

    ESP_LOGI(TAG, "✅ System started successfully");
}
