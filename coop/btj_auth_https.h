#ifndef BTJ_AUTH_HTTPS_H
#define BTJ_AUTH_HTTPS_H
/* Transport adapter for the existing recomp-net account protocol. */
#include <curl/curl.h>
static char btj_auth_origin_url[512];
static char btj_auth_secret_file[512];
static int btj_auth_blocked;

static int btj_auth_origin(const char *url, char *out, size_t cap)
{
    CURLU *u=NULL;
    char *host=NULL,*port=NULL,*origin=NULL;
    const unsigned char *p;
    int ok=0;
    if (!url || strncmp(url,"wss://",6) || strlen(url)>=2048 || !cap) return 0;
    for(p=(const unsigned char *)url; *p; ++p)
        if(*p<=32 || *p==127 || *p=='@' || *p=='#' || *p=='\\') return 0;
    u=curl_url();
    if(!u || curl_url_set(u,CURLUPART_URL,url,0) ||
       curl_url_get(u,CURLUPART_HOST,&host,0) ||
       curl_url_get(u,CURLUPART_PORT,&port,CURLU_DEFAULT_PORT)) goto done;
    if(curl_url_set(u,CURLUPART_SCHEME,"https",0) ||
       curl_url_set(u,CURLUPART_PORT,port,0) ||
       curl_url_set(u,CURLUPART_PATH,"/",0) ||
       curl_url_set(u,CURLUPART_QUERY,NULL,0) ||
       curl_url_get(u,CURLUPART_URL,&origin,0)) goto done;
    if(strlen(origin)>=cap) goto done;
    strcpy(out,origin); ok=1;
done:
    curl_free(host); curl_free(port); curl_free(origin); curl_url_cleanup(u);
    return ok;
}

struct btj_auth_response { char *body; size_t cap, used; };
static size_t btj_auth_receive(char *ptr,size_t size,size_t count,void *opaque)
{
    struct btj_auth_response *r=opaque;
    size_t n;
    if(size && count>SIZE_MAX/size) return 0;
    n=size*count;
    if(n>=r->cap-r->used) return 0; /* fail, not parse a truncated credential */
    memcpy(r->body+r->used,ptr,n);
    r->used+=n; r->body[r->used]=0;
    return n;
}
static int btj_auth_post(const char *path,const char *json,char *body,size_t cap)
{
    CURL *c=NULL;
    struct curl_slist *headers=NULL;
    struct btj_auth_response r={body,cap,0};
    char url[768];
    const char *ca=getenv("BTJ_WSS_CA_FILE");
    long status=0;
    int n,ret=-1;
    if(!body || !cap || !btj_auth_origin_url[0] || !path || strncmp(path,"/auth/",6)) return -1;
    body[0]=0;
    n=snprintf(url,sizeof url,"%s%s",btj_auth_origin_url,path+1);
    if(n<0 || (size_t)n>=sizeof url) return -1;
    c=curl_easy_init();
    headers=curl_slist_append(NULL,"Content-Type: application/json");
    if(!c || !headers) goto done;
#define OPT(k,v) do { if(curl_easy_setopt(c,k,v)!=CURLE_OK) goto done; } while(0)
    OPT(CURLOPT_URL,url);
    OPT(CURLOPT_POST,1L);
    OPT(CURLOPT_POSTFIELDS,json);
    OPT(CURLOPT_POSTFIELDSIZE,(long)strlen(json));
    OPT(CURLOPT_HTTPHEADER,headers);
    OPT(CURLOPT_WRITEFUNCTION,btj_auth_receive);
    OPT(CURLOPT_WRITEDATA,&r);
    OPT(CURLOPT_SSL_VERIFYPEER,1L);
    OPT(CURLOPT_SSL_VERIFYHOST,2L);
    OPT(CURLOPT_SSLVERSION,(long)CURL_SSLVERSION_TLSv1_2);
    OPT(CURLOPT_PROTOCOLS_STR,"https");
    OPT(CURLOPT_FOLLOWLOCATION,0L);
    OPT(CURLOPT_CONNECTTIMEOUT_MS,1500L);
    OPT(CURLOPT_TIMEOUT_MS,4000L);
    OPT(CURLOPT_NOSIGNAL,1L);
    OPT(CURLOPT_PROXY,"");
    if(ca && *ca) OPT(CURLOPT_CAINFO,ca);
#undef OPT
    if(curl_easy_perform(c)!=CURLE_OK ||
       curl_easy_getinfo(c,CURLINFO_RESPONSE_CODE,&status)!=CURLE_OK ||
       status<100 || status>599) goto done;
    ret=(int)status;
done:
    if(ret<0) body[0]=0;
    curl_slist_free_all(headers); curl_easy_cleanup(c);
    return ret;
}
#endif
