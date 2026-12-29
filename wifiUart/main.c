#include <stdio.h>
#include <string.h>
#include "pico/stdlib.h"
#include "pico/cyw43_arch.h"
#include "hardware/uart.h"
#include "hardware/flash.h"
#include "lwip/tcp.h"
#include "lwip/netif.h"
#include "wificred.h"

// Exakte Adresse aus PicoWifi wificred-store.py (0x101F0000 = XIP_BASE + 0x1F0000)
#define WIFI_CRED_ADDR (XIP_BASE + 0x1F0000ul)

// Gemeinsame Baudrate für beide UARTs
#define UART_BAUDRATE 38400

// UART 0 -> TCP Server Port 4000
#define UART0_TX_PIN 0
#define UART0_RX_PIN 1
#define TCP_PORT_0   4000

// UART 1 -> TCP Server Port 4001
#define UART1_TX_PIN 4
#define UART1_RX_PIN 5
#define TCP_PORT_1   4001

typedef struct {
    uart_inst_t *uart;
    uint16_t tcp_port;
    struct tcp_pcb *server_pcb;
    struct tcp_pcb *client_pcb;
} uart_bridge_t;

static uart_bridge_t bridge0 = { .uart = uart0, .tcp_port = TCP_PORT_0 };
static uart_bridge_t bridge1 = { .uart = uart1, .tcp_port = TCP_PORT_1 };

// Callback: Fehler oder Verbindungsabbruch
static void tcp_server_err(void *arg, err_t err) {
    uart_bridge_t *bridge = (uart_bridge_t *)arg;
    printf("[Port %d] Verbindung abgebrochen (Code: %d)\n", bridge->tcp_port, err);
    bridge->client_pcb = NULL;
}

// Callback: Daten vom TCP-Client empfangen -> direkt auf UART schreiben
static err_t tcp_server_recv(void *arg, struct tcp_pcb *tpcb, struct pbuf *p, err_t err) {
    uart_bridge_t *bridge = (uart_bridge_t *)arg;

    if (p == NULL) {
        printf("[Port %d] Client getrennt.\n", bridge->tcp_port);
        tcp_arg(tpcb, NULL);
        tcp_recv(tpcb, NULL);
        tcp_err(tpcb, NULL);
        tcp_close(tpcb);
        bridge->client_pcb = NULL;
        return ERR_OK;
    }

    if (err != ERR_OK) {
        pbuf_free(p);
        return err;
    }

    for (struct pbuf *q = p; q != NULL; q = q->next) {
        uart_write_blocking(bridge->uart, (const uint8_t *)q->payload, q->len);
    }

    tcp_recved(tpcb, p->tot_len);
    pbuf_free(p);
    return ERR_OK;
}

// Callback: Neuer TCP-Client verbindet sich
static err_t tcp_server_accept(void *arg, struct tcp_pcb *newpcb, err_t err) {
    uart_bridge_t *bridge = (uart_bridge_t *)arg;

    if (err != ERR_OK || newpcb == NULL) {
        return ERR_VAL;
    }

    if (bridge->client_pcb != NULL) {
        tcp_abort(bridge->client_pcb);
        bridge->client_pcb = NULL;
    }

    printf("[Port %d] Client verbunden.\n", bridge->tcp_port);
    bridge->client_pcb = newpcb;

    tcp_nagle_disable(newpcb);
    tcp_arg(newpcb, bridge);
    tcp_recv(newpcb, tcp_server_recv);
    tcp_err(newpcb, tcp_server_err);

    return ERR_OK;
}

// TCP-Server-Socket aufsetzen
static bool init_tcp_bridge(uart_bridge_t *bridge) {
    cyw43_arch_lwip_begin();

    bridge->server_pcb = tcp_new_ip_type(IPADDR_TYPE_ANY);
    if (!bridge->server_pcb) {
        cyw43_arch_lwip_end();
        return false;
    }

    if (tcp_bind(bridge->server_pcb, IP_ANY_TYPE, bridge->tcp_port) != ERR_OK) {
        tcp_close(bridge->server_pcb);
        cyw43_arch_lwip_end();
        return false;
    }

    bridge->server_pcb = tcp_listen_with_backlog(bridge->server_pcb, 1);
    tcp_arg(bridge->server_pcb, bridge);
    tcp_accept(bridge->server_pcb, tcp_server_accept);

    cyw43_arch_lwip_end();
    return true;
}

// UART auslesen: senden wenn Client verbunden, sonst verwerfen
static void poll_uart_to_tcp(uart_bridge_t *bridge) {
    if (!uart_is_readable(bridge->uart)) {
        return;
    }

    cyw43_arch_lwip_begin();
    bool client_connected = (bridge->client_pcb != NULL && bridge->client_pcb->state == ESTABLISHED);
    cyw43_arch_lwip_end();

    if (!client_connected) {
        while (uart_is_readable(bridge->uart)) {
            (void)uart_getc(bridge->uart);
        }
        return;
    }

    uint8_t buf[256];
    size_t count = 0;

    while (uart_is_readable(bridge->uart) && count < sizeof(buf)) {
        buf[count++] = uart_getc(bridge->uart);
    }

    if (count > 0) {
        cyw43_arch_lwip_begin();
        if (bridge->client_pcb != NULL && bridge->client_pcb->state == ESTABLISHED) {
            if (tcp_sndbuf(bridge->client_pcb) >= count) {
                if (tcp_write(bridge->client_pcb, buf, count, TCP_WRITE_FLAG_COPY) == ERR_OK) {
                    tcp_output(bridge->client_pcb);
                }
            }
        }
        cyw43_arch_lwip_end();
    }
}

int main() {
    stdio_init_all();
    sleep_ms(2000);

    // UART 0 & UART 1 mit 38400 Baud (8N1) initialisieren
    uart_init(uart0, UART_BAUDRATE);
    gpio_set_function(UART0_TX_PIN, GPIO_FUNC_UART);
    gpio_set_function(UART0_RX_PIN, GPIO_FUNC_UART);

    uart_init(uart1, UART_BAUDRATE);
    gpio_set_function(UART1_TX_PIN, GPIO_FUNC_UART);
    gpio_set_function(UART1_RX_PIN, GPIO_FUNC_UART);

    // WLAN-Chip initialisieren
    if (cyw43_arch_init_with_country(CYW43_COUNTRY_GERMANY)) {
        printf("WLAN Init Fehler\n");
        return 1;
    }
    cyw43_arch_enable_sta_mode();
    cyw43_wifi_pm(&cyw43_state, CYW43_NO_POWERSAVE_MODE);

    // PicoWifi-Credentials aus Flash (0x101F0000) lesen
    const wifi_cred_s *creds = (const wifi_cred_s *)WIFI_CRED_ADDR;
    if (creds->magic != WIFI_CRED_MAGIC || creds->wifi_ssid[0] == '\0') {
        printf("Keine gueltigen PicoWifi-Credentials bei 0x101F0000 gefunden!\n");
        printf("Bitte zuerst wificred.uf2 auf den Pico kopieren.\n");
        while (true) {
            cyw43_arch_gpio_put(CYW43_WL_GPIO_LED_PIN, 1);
            sleep_ms(150);
            cyw43_arch_gpio_put(CYW43_WL_GPIO_LED_PIN, 0);
            sleep_ms(150);
        }
    }

    uint32_t auth = (creds->wifi_auth != 0) ? creds->wifi_auth : CYW43_AUTH_WPA2_AES_PSK;

    printf("Verbinde mit gespeichertem WLAN '%s'...\n", creds->wifi_ssid);
    if (cyw43_arch_wifi_connect_timeout_ms(creds->wifi_ssid, creds->wifi_passwd, auth, 30000)) {
        printf("WLAN/DHCP Fehler\n");
        return 1;
    }

    printf("Verbunden! IP-Adresse: %s\n", ip4addr_ntoa(netif_ip4_addr(netif_default)));

    // Beide TCP-Server starten
    if (!init_tcp_bridge(&bridge0) || !init_tcp_bridge(&bridge1)) {
        printf("TCP-Server Startfehler\n");
        return 1;
    }

    printf("Server bereit (38400 Baud): UART0 -> Port %d | UART1 -> Port %d\n", TCP_PORT_0, TCP_PORT_1);
    cyw43_arch_gpio_put(CYW43_WL_GPIO_LED_PIN, 1);

    while (true) {
        poll_uart_to_tcp(&bridge0);
        poll_uart_to_tcp(&bridge1);
        sleep_ms(1);
    }

    return 0;
}

