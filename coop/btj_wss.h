#ifndef BTJ_WSS_H
#define BTJ_WSS_H
#include <stddef.h>
typedef struct BtjWss BtjWss;
/* Main thread once, before starting connect worker. */
int btj_wss_init(void);
int btj_wss_parse_url(const char *, char *, size_t, int *, char *, size_t);
int btj_wss_open(const char *, const char *, size_t, long, BtjWss **);
void btj_wss_close(BtjWss *);
const char *btj_wss_peer_ip(BtjWss *);
int btj_wss_queue(BtjWss *, const char *);
int btj_wss_flush(BtjWss *);
int btj_wss_recv(BtjWss *, char *, size_t);
#endif
