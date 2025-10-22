#include "http_module.h"

#include <inttypes.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "esp_log.h"
#include "esp_crt_bundle.h"
#include "esp_http_client.h"
#include "lwip/inet.h"
#include "lwip/netdb.h"
#include "lwip/sockets.h"
#include "ping/ping_sock.h"

static const char *TAG = "http_module";
static esp_ping_handle_t ping_handle;
static bool ping_active;

typedef struct {
    char *buffer;
    size_t length;
} http_response_buffer_t;

static void test_on_ping_success(esp_ping_handle_t hdl, void *args)
{
    (void) args;

    uint8_t ttl;
    uint16_t seqno;
    uint32_t elapsed_time;
    uint32_t recv_len;
    ip_addr_t target_addr;

    esp_ping_get_profile(hdl, ESP_PING_PROF_SEQNO, &seqno, sizeof(seqno));
    esp_ping_get_profile(hdl, ESP_PING_PROF_TTL, &ttl, sizeof(ttl));
    esp_ping_get_profile(hdl, ESP_PING_PROF_IPADDR, &target_addr, sizeof(target_addr));
    esp_ping_get_profile(hdl, ESP_PING_PROF_SIZE, &recv_len, sizeof(recv_len));
    esp_ping_get_profile(hdl, ESP_PING_PROF_TIMEGAP, &elapsed_time, sizeof(elapsed_time));

    printf("%" PRIu32 " bytes from %s icmp_seq=%" PRIu16 " ttl=%u time=%" PRIu32 " ms\n",
           recv_len, ipaddr_ntoa(&target_addr), seqno, (unsigned int) ttl, elapsed_time);
}

static void test_on_ping_timeout(esp_ping_handle_t hdl, void *args)
{
    (void) args;

    uint16_t seqno;
    ip_addr_t target_addr;
    esp_ping_get_profile(hdl, ESP_PING_PROF_SEQNO, &seqno, sizeof(seqno));
    esp_ping_get_profile(hdl, ESP_PING_PROF_IPADDR, &target_addr, sizeof(target_addr));
    printf("From %s icmp_seq=%" PRIu16 " timeout\n", ipaddr_ntoa(&target_addr), seqno);
}

static void test_on_ping_end(esp_ping_handle_t hdl, void *args)
{
    (void) args;

    uint32_t transmitted;
    uint32_t received;
    uint32_t total_time_ms;

    esp_ping_get_profile(hdl, ESP_PING_PROF_REQUEST, &transmitted, sizeof(transmitted));
    esp_ping_get_profile(hdl, ESP_PING_PROF_REPLY, &received, sizeof(received));
    esp_ping_get_profile(hdl, ESP_PING_PROF_DURATION, &total_time_ms, sizeof(total_time_ms));

    printf("%" PRIu32 " packets transmitted, %" PRIu32 " received, time %" PRIu32 "ms\n",
           transmitted, received, total_time_ms);

    esp_ping_delete_session(hdl);
    ping_handle = NULL;
    ping_active = false;
}

static esp_err_t http_event_handler(esp_http_client_event_t *evt)
{
    http_response_buffer_t *response = (http_response_buffer_t *) evt->user_data;

    switch (evt->event_id) {
    case HTTP_EVENT_ON_DATA:
        if (evt->data && evt->data_len > 0 && response) {
            size_t new_length = response->length + evt->data_len;
            char *new_buffer = realloc(response->buffer, new_length + 1);
            if (new_buffer == NULL) {
                ESP_LOGE(TAG, "Failed to allocate memory for HTTP response");
                return ESP_FAIL;
            }
            response->buffer = new_buffer;
            memcpy(response->buffer + response->length, evt->data, evt->data_len);
            response->length = new_length;
            response->buffer[response->length] = '\0';
        }
        break;
    default:
        break;
    }

    return ESP_OK;
}

bool test_ping_google(void)
{
    if (ping_active) {
        ESP_LOGW(TAG, "Ping already running");
        return false;
    }

    struct addrinfo hint = { 0 };
    struct addrinfo *res = NULL;
    hint.ai_family = AF_INET;
    int err = getaddrinfo("www.espressif.com", NULL, &hint, &res);
    if (err != 0 || res == NULL) {
        ESP_LOGE(TAG, "getaddrinfo failed: %d", err);
        if (res) {
            freeaddrinfo(res);
        }
        return false;
    }

    ip_addr_t target_addr = { 0 };
    if (res->ai_family == AF_INET) {
        struct in_addr addr4 = ((struct sockaddr_in *) (res->ai_addr))->sin_addr;
        inet_addr_to_ip4addr(ip_2_ip4(&target_addr), &addr4);
    } else {
        ESP_LOGE(TAG, "Resolved address is not IPv4");
        freeaddrinfo(res);
        return false;
    }
    freeaddrinfo(res);

    esp_ping_config_t ping_config = ESP_PING_DEFAULT_CONFIG();
    ping_config.target_addr = target_addr;
    ping_config.count = 5;

    esp_ping_callbacks_t cbs = {
        .on_ping_success = test_on_ping_success,
        .on_ping_timeout = test_on_ping_timeout,
        .on_ping_end = test_on_ping_end,
    };

    esp_err_t ret = esp_ping_new_session(&ping_config, &cbs, &ping_handle);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "Failed to create ping session: %s", esp_err_to_name(ret));
        ping_handle = NULL;
        return false;
    }

    ESP_LOGI(TAG, "Starting ping to www.espressif.com");
    ret = esp_ping_start(ping_handle);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "Failed to start ping: %s", esp_err_to_name(ret));
        esp_ping_delete_session(ping_handle);
        ping_handle = NULL;
        ping_active = false;
        return false;
    }

    ping_active = true;
    return true;
}

char *http_get_text(const char *url)
{
    if (url == NULL) {
        ESP_LOGE(TAG, "URL is NULL");
        return NULL;
    }

    http_response_buffer_t response = { 0 };

    esp_http_client_config_t config = {
        .url = url,
        .event_handler = http_event_handler,
        .user_data = &response,
        .crt_bundle_attach = esp_crt_bundle_attach,
    };

    esp_http_client_handle_t client = esp_http_client_init(&config);
    if (client == NULL) {
        ESP_LOGE(TAG, "Failed to initialise HTTP client");
        return NULL;
    }

    esp_err_t err = esp_http_client_perform(client);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "HTTP GET request failed: %s", esp_err_to_name(err));
        esp_http_client_cleanup(client);
        free(response.buffer);
        return NULL;
    }

    int status = esp_http_client_get_status_code(client);
    long long length = esp_http_client_get_content_length(client);
    ESP_LOGI(TAG, "HTTP GET Status = %d, content_length = %lld", status, length);

    esp_http_client_cleanup(client);
    return response.buffer;
}
