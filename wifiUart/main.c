#include <stdio.h>
#include <string.h>
#include "pico/stdlib.h"
#include "pico/cyw43_arch.h"
#include "hardware/uart.h"
#include "hardware/irq.h"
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

// Puffergrößen pro UART (jeweils 2 KB für Senden & Empfangen)
#define TX_RING_SIZE 2048
#define RX_RING_SIZE 2048

typedef struct {
    uart_inst_t *uart;
    uint16_t tcp_port;
    struct tcp_pcb *server_pcb;
    struct tcp_pcb *client_pcb;

    // Non-blocking Ringpuffer für TCP -> UART
    uint8_t tx_buf[TX_RING_SIZE];
    volatile uint16_t tx_head;
    volatile uint16_t tx_tail;

    // Interrupt-gesteuerter Ringpuffer für UART -> TCP
    uint8_t rx_buf[RX_RING_SIZE];
    volatile uint16_t rx_head;
    volatile uint16_t rx_tail;
} uart_bridge_t;

static uart_bridge_t bridge0 = { .uart = uart0, .tcp_port = TCP_PORT_0 };
static uart_bridge_t bridge1 = { .uart = uart1, .tcp_port = TCP_PORT_1 };

static inline uint16_t tx_ring_free(const uart_bridge_t *b) {
    return (b->tx_tail - b->tx_head - 1 + TX_RING_SIZE) % TX_RING_SIZE;
}

static inline uint16_t rx_ring_count(const uart_bridge_t *b) {
    return (b->rx_head - b->rx_tail + RX_RING_SIZE) % RX_RING_SIZE;
}

// Gemeinsame RX-Interrupt-Routine für schnelles, verlustfreies Einsammeln
static inline void handle_uart_rx_irq(uart_bridge_t *bridge) {
    while (uart_is_readable(bridge->uart)) {
        uint8_t ch = uart_getc(bridge->uart);
        uint16_t next_head = (bridge->rx_head + 1) % RX_RING_SIZE;
        if (next_head != bridge->rx_tail) {
            bridge->rx_buf[bridge->rx_head] = ch;
            bridge->rx_head = next_head;
        }
        // Falls Ringpuffer voll ist, wird das Byte verworfen (kein Überlauf)
    }
}

static void on_uart0_rx(void) {
    handle_uart_rx_irq(&bridge0);
}

static void on_uart1_rx(void) {
    handle_uart_rx_irq(&bridge1);
}

// Callback: Fehler oder Verbindungsabbruch
static void tcp_server_err(void *arg, err_t err) {
    uart_bridge_t *bridge = (uart_bridge_t *)arg;
    printf("[Port %d] Verbindung abgebrochen (Code: %d)\n", bridge->tcp_port, err);
    bridge->client_pcb = NULL;
    bridge->tx_head = bridge->tx_tail = 0;
    bridge->rx_head = bridge->rx_tail = 0;
}

// Callback: Daten vom TCP-Client empfangen -> non-blocking in TX-Ringpuffer kopieren
static err_t tcp_server_recv(void *arg, struct tcp_pcb *tpcb, struct pbuf *p, err_t err) {
    uart_bridge_t *bridge = (uart_bridge_t *)arg;

    if (p == NULL) {
        printf("[Port %d] Client getrennt.\n", bridge->tcp_port);
        tcp_arg(tpcb, NULL);
        tcp_recv(tpcb, NULL);
        tcp_err(tpcb, NULL);
        tcp_close(tpcb);
        bridge->client_pcb = NULL;
        bridge->tx_head = bridge->tx_tail = 0;
        bridge->rx_head = bridge->rx_tail = 0;
        return ERR_OK;
    }

    if (err != ERR_OK) {
        pbuf_free(p);
        return err;
    }

    if (tx_ring_free(bridge) < p->tot_len) {
        return ERR_MEM;
    }

    for (struct pbuf *q = p; q != NULL; q = q->next) {
        const uint8_t *src = (const uint8_t *)q->payload;
        for (uint16_t i = 0; i < q->len; i++) {
            bridge->tx_buf[bridge->tx_head] = src[i];
            bridge->tx_head = (bridge->tx_head + 1) % TX_RING_SIZE;
        }
    }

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
    bridge->tx_head = bridge->tx_tail = 0;
    bridge->rx_head = bridge->rx_tail = 0;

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

// Non-blocking: Bytes aus TX-Ringpuffer ins UART-FIFO schieben und TCP-Window öffnen
static void poll_tcp_to_uart(uart_bridge_t *bridge) {
    uint16_t sent_bytes = 0;

    while (bridge->tx_head != bridge->tx_tail && uart_is_writable(bridge->uart)) {
        uart_putc_raw(bridge->uart, bridge->tx_buf[bridge->tx_tail]);
        bridge->tx_tail = (bridge->tx_tail + 1) % TX_RING_SIZE;
        sent_bytes++;
    }

    if (sent_bytes > 0) {
        cyw43_arch_lwip_begin();
        if (bridge->client_pcb != NULL && bridge->client_pcb->state == ESTABLISHED) {
            tcp_recved(bridge->client_pcb, sent_bytes);
        }
        cyw43_arch_lwip_end();
    }
}

// RX-Ringpuffer leeren: senden wenn Client verbunden, sonst verwerfen
static void poll_uart_to_tcp(uart_bridge_t *bridge) {
    uint16_t available = rx_ring_count(bridge);
    if (available == 0) {
        return;
    }

    cyw43_arch_lwip_begin();
    bool client_connected = (bridge->client_pcb != NULL && bridge->client_pcb->state == ESTABLISHED);

    // Kein Client verbunden -> RX-Ringpuffer einfach verwerfen
    if (!client_connected) {
        bridge->rx_tail = bridge->rx_head;
        cyw43_arch_lwip_end();
        return;
    }

    u16_t snd_buf = tcp_sndbuf(bridge->client_pcb);
    if (snd_buf == 0) {
        // TCP-Sendepuffer gerade voll -> Bytes bleiben sicher im RX-Ringpuffer warten!
        cyw43_arch_lwip_end();
        return;
    }

    // Maximal so viele Bytes entnehmen, wie Platz im TCP-Sendepuffer ist
    uint16_t to_send = available;
    if (to_send > snd_buf) {
        to_send = snd_buf;
    }
    if (to_send > 512) {
        to_send = 512;
    }

    uint8_t tmp[512];
    uint16_t tail = bridge->rx_tail;
    for (uint16_t i = 0; i < to_send; i++) {
        tmp[i] = bridge->rx_buf[tail];
        tail = (tail + 1) % RX_RING_SIZE;
    }

    if (tcp_write(bridge->client_pcb, tmp, to_send, TCP_WRITE_FLAG_COPY) == ERR_OK) {
        bridge->rx_tail = tail; // Erst vorrücken, wenn lwIP die Daten angenommen hat!
        tcp_output(bridge->client_pcb);
    }

    cyw43_arch_lwip_end();
}

static void setup_uarts(void) {
    // UART 0 mit 38400 Baud (8N1) + RX-Interrupt
    uart_init(uart0, UART_BAUDRATE);
    gpio_set_function(UART0_TX_PIN, GPIO_FUNC_UART);
    gpio_set_function(UART0_RX_PIN, GPIO_FUNC_UART);
    uart_set_fifo_enabled(uart0, true);
    irq_set_exclusive_handler(UART0_IRQ, on_uart0_rx);
    irq_set_enabled(UART0_IRQ, true);
    uart_set_irq_enables(uart0, true, false);

    // UART 1 mit 38400 Baud (8N1) + RX-Interrupt
    uart_init(uart1, UART_BAUDRATE);
    gpio_set_function(UART1_TX_PIN, GPIO_FUNC_UART);
    gpio_set_function(UART1_RX_PIN, GPIO_FUNC_UART);
    uart_set_fifo_enabled(uart1, true);
    irq_set_exclusive_handler(UART1_IRQ, on_uart1_rx);
    irq_set_enabled(UART1_IRQ, true);
    uart_set_irq_enables(uart1, true, false);
}

int main() {
    stdio_init_all();
    sleep_ms(2000);

    setup_uarts();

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
        poll_tcp_to_uart(&bridge0);
        poll_tcp_to_uart(&bridge1);
        poll_uart_to_tcp(&bridge0);
        poll_uart_to_tcp(&bridge1);
        tight_loop_contents();
    }

    return 0;
}

