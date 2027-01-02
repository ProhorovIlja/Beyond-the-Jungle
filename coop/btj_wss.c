/* Transport only: the pinned PSX lobby owns JSON, room and ICE semantics. */
#include "btj_wss.h"
#include <curl/curl.h>
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#if LIBCURL_VERSION_NUM < 0x080e00
#error "libcurl 8.14 or newer required"
#endif
#define TX_COUNT 64u
#define TX_BYTES (512u * 1024u)
struct BtjWss {
    CURL *curl;
    char *rx;
    size_t rlen, cap, bytes;
    unsigned head, count;
    struct { char *data; size_t len, off; } tx[TX_COUNT];
};
int btj_wss_init(void)
{
    static int state;
    if (!state) {
        const curl_version_info_data *v;
        const char *const *p;
        state = -1;
        if (curl_global_init(CURL_GLOBAL_DEFAULT) != CURLE_OK) return -1;
        v = curl_version_info(CURLVERSION_NOW);
        if (!v || v->version_num < 0x080e00 || !(v->features & CURL_VERSION_SSL))
            return -1;
        for (p = v->protocols; p && *p; ++p)
            if (!strcmp(*p, "wss")) state = 1;
    }
    return state == 1 ? 0 : -1;
}
int btj_wss_parse_url(const char *url, char *host, size_t hcap, int *port,
                      char *path, size_t pcap)
{
    CURLU *u;
    char *h = NULL, *p = NULL, *n = NULL, *q = NULL, *extra = NULL;
    int secure, ret = -1;
    const unsigned char *c;
    if (!url || !host || !path || !port || !hcap || !pcap || strlen(url) >= 2048)
        return -1;
    for (c = (const unsigned char *)url; *c; ++c)
        if (*c <= 32 || *c == 127 || *c == '#' || *c == '@' || *c == '\\') return -1;
    secure = !strncmp(url, "wss://", 6);
    if (!secure && strncmp(url, "ws://", 5)) return -1;
    u = curl_url();
    if (!u) return -1;
    if (curl_url_set(u, CURLUPART_URL, url, 0) ||
        curl_url_get(u, CURLUPART_HOST, &h, 0) ||
        curl_url_get(u, CURLUPART_PATH, &p, 0) ||
        curl_url_get(u, CURLUPART_PORT, &n, CURLU_DEFAULT_PORT)) goto done;
    if ((!secure && strcmp(h, "127.0.0.1")) || strlen(h) >= hcap ||
        curl_url_get(u, CURLUPART_USER, &extra, 0) == CURLUE_OK) goto done;
    if (curl_url_get(u, CURLUPART_QUERY, &q, 0) == CURLUE_OK && !secure) goto done;
    if (strlen(p) >= pcap) goto done;
    *port = atoi(n);
    if (*port <= 0 || *port > 65535) goto done;
    memcpy(host, h, strlen(h)+1);
    memcpy(path, p, strlen(p)+1);
    ret = 0;
done:
    curl_free(h); curl_free(p); curl_free(n); curl_free(q); curl_free(extra);
    curl_url_cleanup(u);
    return ret;
}
int btj_wss_open(const char *url, const char *ca, size_t cap, long timeout, BtjWss **out)
{
    BtjWss *s;
    CURLcode rc = CURLE_FAILED_INIT;
    char host[256], path[2048];
    int port;
    if (!out) return -1;
    *out = NULL;
    if (!url || strncmp(url, "wss://", 6) ||
        btj_wss_parse_url(url, host, sizeof host, &port, path, sizeof path) ||
        cap < 2 || cap > TX_BYTES || timeout <= 0) return -1;
    s = calloc(1, sizeof *s);
    if (!s) return -1;
    s->cap = cap;
    s->rx = malloc(cap);
    s->curl = curl_easy_init();
    if (!s->rx || !s->curl) goto fail;
#define OPT(k,v) do { rc = curl_easy_setopt(s->curl, (k), (v)); if (rc) goto fail; } while (0)
    OPT(CURLOPT_URL, url);
    OPT(CURLOPT_CONNECT_ONLY, 2L);
    OPT(CURLOPT_SSL_VERIFYPEER, 1L);
    OPT(CURLOPT_SSL_VERIFYHOST, 2L);
    OPT(CURLOPT_SSLVERSION, (long)CURL_SSLVERSION_TLSv1_2);
    OPT(CURLOPT_PROTOCOLS_STR, "wss");
    OPT(CURLOPT_FOLLOWLOCATION, 0L);
    OPT(CURLOPT_HTTP_VERSION, (long)CURL_HTTP_VERSION_1_1);
    OPT(CURLOPT_CONNECTTIMEOUT_MS, timeout);
    OPT(CURLOPT_TIMEOUT_MS, timeout);
    OPT(CURLOPT_NOSIGNAL, 1L);
    OPT(CURLOPT_PROXY, "");
    if (ca && *ca) OPT(CURLOPT_CAINFO, ca);
#undef OPT
    rc = curl_easy_perform(s->curl);
    if (rc != CURLE_OK) goto fail;
    *out = s;
    return 0;
fail:
    fprintf(stderr, "btj_wss: connect failed (%d)\n", (int)rc);
    btj_wss_close(s);
    return -1;
}
void btj_wss_close(BtjWss *s)
{
    unsigned i;
    if (!s) return;
    if (s->curl) curl_easy_cleanup(s->curl);
    for (i=0;i<TX_COUNT;i++) free(s->tx[i].data);
    free(s->rx); free(s);
}
const char *btj_wss_peer_ip(BtjWss *s)
{
    char *ip = NULL;
    if (s) curl_easy_getinfo(s->curl, CURLINFO_PRIMARY_IP, &ip);
    return ip ? ip : "";
}
int btj_wss_queue(BtjWss *s, const char *text)
{
    size_t len;
    unsigned i;
    if (!s || !text) return -1;
    len = strlen(text);
    if (!len || len >= s->cap || len > TX_BYTES - s->bytes || s->count == TX_COUNT) return -1;
    i = (s->head+s->count)%TX_COUNT;
    s->tx[i].data = malloc(len);
    if (!s->tx[i].data) return -1;
    memcpy(s->tx[i].data,text,len);
    s->tx[i].len=len; s->tx[i].off=0; s->count++; s->bytes+=len;
    return 0;
}
int btj_wss_flush(BtjWss *s)
{
    unsigned budget=64;
    if (!s) return -1;
    while (s->count && budget--) {
        unsigned i=s->head;
        size_t sent=0, left=s->tx[i].len-s->tx[i].off;
        CURLcode rc=curl_ws_send(s->curl,s->tx[i].data+s->tx[i].off,left,&sent,0,CURLWS_TEXT);
        if (sent>left || (rc!=CURLE_OK && rc!=CURLE_AGAIN)) return -1;
        s->tx[i].off+=sent;
        if (s->tx[i].off==s->tx[i].len) {
            s->bytes-=s->tx[i].len; free(s->tx[i].data);
            s->tx[i].data=NULL; s->head=(i+1)%TX_COUNT; s->count--;
        }
        if (rc==CURLE_AGAIN || !sent) break;
    }
    return 0;
}
int btj_wss_recv(BtjWss *s, char *out, size_t cap)
{
    unsigned budget=64;
    if (!s || !out || !cap) return -1;
    while (budget--) {
        char buf[4096];
        size_t n=0;
        const struct curl_ws_frame *m=NULL;
        CURLcode rc=curl_ws_recv(s->curl,buf,sizeof buf,&n,&m);
        if (rc==CURLE_AGAIN) return 0;
        if (rc!=CURLE_OK || !m || (m->flags & (CURLWS_CLOSE|CURLWS_BINARY))) return -1;
        if (m->flags & (CURLWS_PING|CURLWS_PONG)) continue;
        if (!(m->flags & CURLWS_TEXT) || n >= s->cap-s->rlen ||
            m->bytesleft < 0 || (curl_off_t)(s->cap-s->rlen-n-1) < m->bytesleft ||
            memchr(buf,0,n)) return -1;
        memcpy(s->rx+s->rlen,buf,n); s->rlen+=n;
        if (!m->bytesleft && !(m->flags & CURLWS_CONT)) {
            if (s->rlen>=cap) return -1;
            memcpy(out,s->rx,s->rlen); out[s->rlen]=0; s->rlen=0;
            return 1;
        }
    }
    return 0;
}
