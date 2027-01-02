#include "btj_wss.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include <time.h>
static void nap(void) { struct timespec t={0,1000000}; nanosleep(&t,0); }
int main(int argc,char **argv)
{
    BtjWss *s=NULL;
    char h[256],p[256],buf[16384];
    int port,rc,n=0;
    assert(argc==4 && !btj_wss_init());
    assert(!btj_wss_parse_url("wss://localhost/x",h,sizeof h,&port,p,sizeof p) && port==443);
    assert(!btj_wss_parse_url("ws://127.0.0.1:8765/",h,sizeof h,&port,p,sizeof p) && port==8765);
    assert(btj_wss_parse_url("ws://example.com:8765/",h,sizeof h,&port,p,sizeof p)<0);
    assert(btj_wss_parse_url("wss://u:p@localhost/",h,sizeof h,&port,p,sizeof p)<0);
    assert(btj_wss_parse_url("wss://localhost/#x",h,sizeof h,&port,p,sizeof p)<0);
    rc=btj_wss_open(argv[1],strcmp(argv[2],"-")?argv[2]:NULL,sizeof buf,3000,&s);
    if (!strcmp(argv[3],"reject")) { assert(rc<0 && !s); puts("REJECT PASS"); return 0; }
    assert(!rc && s && btj_wss_peer_ip(s)[0]);
    if (!strcmp(argv[3],"flow")) {
        assert(!btj_wss_queue(s,"hello") && !btj_wss_queue(s,"ready"));
        for(int i=0;i<5000;i++) {
            assert(!btj_wss_flush(s));
            rc=btj_wss_recv(s,buf,sizeof buf);
            if(rc<0) break;
            if(rc==1) {
                if(n==0){assert(strlen(buf)==10000); for(int j=0;j<10000;j++)assert(buf[j]=='a'+j%26);}
                if(n==1){assert(!strcmp(buf,"ack"));}
                n++;
            }
            if(n==2) break;
            nap();
        }
        assert(n==2);
        puts("FLOW PASS: two ordered TX, 10000-byte fragmented RX, ping, ack");
    } else {
        for(int i=0;i<5000;i++){rc=btj_wss_recv(s,buf,sizeof buf);if(rc<0)break;assert(rc==0);nap();}
        assert(rc<0); puts("INVALID FRAME PASS");
    }
    btj_wss_close(s);
    return 0;
}
