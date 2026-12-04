#include "reporting.h"

#include <stdio.h>
#include <string.h>

#include "pico/cyw43_arch.h"
#include "lwip/altcp.h"
#include "lwip/altcp_tls.h"
#include "lwip/ip_addr.h"
#include "lwip/pbuf.h"
#include "mbedtls/ssl.h"
#include "mbedtls/debug.h"

#include "secrets.h"

static struct altcp_tls_config *tls_config = NULL;
static struct altcp_pcb *connection = NULL;
static bool request_done = true;

static char http_request[1024];

// THIS WAS USED FOR DEBUGGING
// static void tls_debug(
//     void *context,
//     int level,
//     const char *file,
//     int line,
//     const char *message)
// {
//     (void)context;
//     (void)level;
//     (void)file;

//     printf("TLS [%d]: %s", line, message);
// }


static err_t close_tls_pcb(void)
{
    bool aborted = false;

    if (connection != NULL) {
        altcp_arg(connection, NULL);
        altcp_recv(connection, NULL);
        altcp_err(connection, NULL);

        if (altcp_close(connection) != ERR_OK) {
            altcp_abort(connection);
            aborted = true;
        }

        connection = NULL;
    }

    if (tls_config != NULL) {
        altcp_tls_free_config(tls_config);
        tls_config = NULL;
    }

    request_done = true;
    return aborted ? ERR_ABRT : ERR_OK;
}


static void on_tls_err(void *arg, err_t err)
{
    (void)arg;

    printf("TLS/TCP error: %d\n", (int)err);

    // lwIP already freed the connection.
    connection = NULL;

    if (tls_config != NULL) {
        altcp_tls_free_config(tls_config);
        tls_config = NULL;
    }

    request_done = true;
}


static err_t on_tls_recv(void *arg, struct altcp_pcb *pcb, struct pbuf *p, err_t err)
{
    (void)arg;

    if (p == NULL) {
        //printf("\n--- Connection closed by Flask server ---\n");
        return close_tls_pcb();
    }

    if (err != ERR_OK) {
        pbuf_free(p);
        return close_tls_pcb();
    }

    // THIS WAS USED FOR DEBUGGING
    // for (struct pbuf *q = p; q != NULL; q = q->next) {
    //     printf("%.*s", (int)q->len, (const char *)q->payload);
    // }

    altcp_recved(pcb, p->tot_len);
    pbuf_free(p);

    return ERR_OK;
}


static err_t on_tls_connected(
    void *arg,
    struct altcp_pcb *pcb,
    err_t err)
{
    (void)arg;

    if (err != ERR_OK) {
        printf("Handshake failed: %d\n", (int)err);
        return close_tls_pcb();
    }

    //printf("TLS handshake succeeded! Sending request...\n");

    err_t write_err = altcp_write(
        pcb,
        http_request,
        (uint16_t)strlen(http_request),
        TCP_WRITE_FLAG_COPY
    );

    if (write_err != ERR_OK) {
        printf("Write error: %d\n", (int)write_err);
        return close_tls_pcb();
    }

    err_t output_err = altcp_output(pcb);

    if (output_err != ERR_OK) {
        printf("Output error: %d\n", (int)output_err);
        return close_tls_pcb();
    }

    return ERR_OK;
}


static bool start_https_request(
    const char *method,
    const char *path,
    const char *body)
{
    ip_addr_t server_ip;

    if (!ipaddr_aton(FLASK_IP, &server_ip)) {
        printf("Invalid IP address\n");
        return false;
    }

    cyw43_arch_lwip_begin();

    if (!request_done) {
        cyw43_arch_lwip_end();
        return false;
    }

    int length;

    if (body != NULL) {
        length = snprintf(
            http_request,
            sizeof http_request,
            "%s %s HTTP/1.1\r\n"
            "Host: " FLASK_IP ":%u\r\n"
            "Content-Type: application/json\r\n"
            "Content-Length: %u\r\n"
            "Connection: close\r\n"
            "\r\n"
            "%s",
            method,
            path,
            (unsigned)FLASK_PORT,
            (unsigned)strlen(body),
            body
        );
    } else {
        length = snprintf(
            http_request,
            sizeof http_request,
            "%s %s HTTP/1.1\r\n"
            "Host: " FLASK_IP ":%u\r\n"
            "Connection: close\r\n"
            "\r\n",
            method,
            path,
            (unsigned)FLASK_PORT
        );
    }

    if (length < 0 || length >= (int)sizeof http_request) {
        cyw43_arch_lwip_end();
        return false;
    }

    // HTTPS encryption without server certificate verification.
    tls_config = altcp_tls_create_config_client(NULL, 0);

    if (tls_config == NULL) {
        printf("Failed to create TLS configuration\n");
        cyw43_arch_lwip_end();
        return false;
    }

    connection = altcp_tls_new(tls_config, IPADDR_TYPE_V4);

    if (connection == NULL) {
        printf("Failed to allocate TLS PCB\n");
        close_tls_pcb();
        cyw43_arch_lwip_end();
        return false;
    }


    mbedtls_ssl_context *ssl = (mbedtls_ssl_context *)altcp_tls_context(connection);

    // THIS WAS USED FOR DEBUGGING
    // if (ssl != NULL) {
    //     printf("TLS debug enabled\r\n");
    //     mbedtls_ssl_conf_dbg(
    //         (mbedtls_ssl_config *)ssl->conf,
    //         tls_debug,
    //         NULL
    //     );

    //     mbedtls_debug_set_threshold(2);
    // }

    // Keep your existing check below.
    if (ssl == NULL ||
        mbedtls_ssl_set_hostname(ssl, FLASK_IP) != 0)
    {
        close_tls_pcb();
        cyw43_arch_lwip_end();
        return false;
    }

    if (ssl == NULL ||
        mbedtls_ssl_set_hostname(ssl, FLASK_IP) != 0)
    {
        close_tls_pcb();
        cyw43_arch_lwip_end();
        return false;
    }

    altcp_recv(connection, on_tls_recv);
    altcp_err(connection, on_tls_err);

    request_done = false;

    err_t err = altcp_connect(
        connection,
        &server_ip,
        FLASK_PORT,
        on_tls_connected
    );

    if (err != ERR_OK) {
        printf("altcp_connect failed: %d\n", (int)err);
        close_tls_pcb();
        cyw43_arch_lwip_end();
        return false;
    }

    cyw43_arch_lwip_end();
    return true;
}


void send_https_get(void)
{
    start_https_request("GET", "/passwd", NULL);
}


bool https_request_done(void)
{
    cyw43_arch_lwip_begin();
    bool done = request_done;
    cyw43_arch_lwip_end();

    return done;
}


bool report_event(
    const char *event,
    bool door_open,
    bool ambient_ok,
    bool password_ok,
    bool person_present,
    const char *rtc_time)
{
    if (event == NULL || rtc_time == NULL) {
        return false;
    }

    // Restrict strings to characters safe for this JSON format.
    if (event[0] == '\0' ||
        strspn(event, "abcdefghijklmnopqrstuvwxyz_") != strlen(event) ||
        strlen(rtc_time) != 19 ||
        strspn(rtc_time, "0123456789-T:") != 19)
    {
        return false;
    }

    char body[512];

    int length = snprintf(
        body,
        sizeof body,
        "{"
        "\"station\":\"group3\","
        "\"event\":\"%s\","
        "\"rtc_time\":\"%s\","
        "\"door_open\":%s,"
        "\"ambient_ok\":%s,"
        "\"password_ok\":%s,"
        "\"person_present\":%s"
        "}",
        event,
        rtc_time,
        door_open ? "true" : "false",
        ambient_ok ? "true" : "false",
        password_ok ? "true" : "false",
        person_present ? "true" : "false"
    );

    if (length < 0 || length >= (int)sizeof body) {
        return false;
    }

    return start_https_request("POST", "/log", body);
}


bool report_new_password(const char *password)
{
    if (password == NULL ||
        strlen(password) != 6 ||
        strspn(password, "ABCD0123456789*#") != 6)
    {
        return false;
    }

    char body[64];

    snprintf(
        body,
        sizeof body,
        "{\"password\":\"%s\"}",
        password
    );

    return start_https_request("POST", "/password", body);
}