/* Educational, isolated eBGP-like lab: real basic BGP wire messages, not a full router. */
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>
#include <unistd.h>
#include <errno.h>
#include <sys/socket.h>
#include <arpa/inet.h>
#include <signal.h>
#define PORT 1179
#define MAX 4096
static int transfer(int fd, unsigned char *p, size_t n, int tx){while(n){ssize_t k=tx?send(fd,p,n,0):recv(fd,p,n,0);if(k<0&&errno==EINTR)continue;if(k<=0)return -1;p+=k;n-=(size_t)k;}return 0;}
static int message(int fd,int type,const unsigned char *body,size_t n){unsigned char b[MAX];if(n>MAX-19)return -1;memset(b,255,16);b[16]=(n+19)>>8;b[17]=(n+19)&255;b[18]=type;if(n)memcpy(b+19,body,n);return transfer(fd,b,n+19,1);}
static int receive(int fd,unsigned char *b,size_t *n){unsigned char h[19];if(transfer(fd,h,19,0))return -1;for(int i=0;i<16;i++)if(h[i]!=255)return -1;size_t len=((size_t)h[16]<<8)|h[17];if(len<19||len>MAX)return -1;*n=len-19;if(transfer(fd,b,*n,0))return -1;return h[18];}
typedef struct {unsigned asn[32];size_t count;unsigned preference;int valid;} Route;
static int loop(const Route *r,unsigned local){for(size_t i=0;i<r->count;i++)if(r->asn[i]==local)return 1;return 0;}
static int better(const Route *a,const Route *b){return a->valid&&(!b->valid||a->preference>b->preference||(a->preference==b->preference&&a->count<b->count));}
static void algorithm(void){Route a={{65001},1,100,1},b={{65002,65003},2,200,1},c={{65000,65004},2,300,1};c.valid=!loop(&c,65000);Route best=a;if(better(&b,&best))best=b;if(better(&c,&best))best=c;printf("Loop route rejected: %s\nBest path: AS%u (LOCAL_PREF %u, length %zu)\n",c.valid?"no":"yes",best.asn[0],best.preference,best.count);}
int main(int argc,char **argv){if(argc!=2){fprintf(stderr,"usage: %s listen|connect|algorithm\n",argv[0]);return 1;}if(!strcmp(argv[1],"algorithm")){algorithm();return 0;}int server=!strcmp(argv[1],"listen");if(!server&&strcmp(argv[1],"connect"))return 1;signal(SIGPIPE,SIG_IGN);int s=socket(AF_INET,SOCK_STREAM,0),fd=s,one=1,status=1;struct sockaddr_in a={0};a.sin_family=AF_INET;a.sin_port=htons(PORT);a.sin_addr.s_addr=htonl(INADDR_LOOPBACK);if(s<0)return 1;setsockopt(s,SOL_SOCKET,SO_REUSEADDR,&one,sizeof one);if(server){if(bind(s,(void*)&a,sizeof a)||listen(s,1)){perror("listen");goto done;}puts("Listening on 127.0.0.1:1179");fflush(stdout);fd=accept(s,NULL,NULL);if(fd<0)goto done;}else if(connect(s,(void*)&a,sizeof a)){perror("connect");goto done;}unsigned asn=server?65001:65002;unsigned char o[10]={4,asn>>8,asn&255,0,0,10,0,0,server?1:2,0},b[MAX];size_t n;puts("OpenSent");if(message(fd,1,o,10)||receive(fd,b,&n)!=1||n!=10||b[0]!=4||b[3]||b[4]||b[9])goto done;printf("Peer AS%u\n",(unsigned)b[1]*256+b[2]);puts("OpenConfirm");if(message(fd,4,NULL,0)||receive(fd,b,&n)!=4||n)goto done;puts("Established");if(server){unsigned char u[]={0,0,0,18,0x40,1,1,0,0x40,2,4,2,1,0xfd,0xe9,0x40,3,4,127,0,0,1,24,203,0,113};if(message(fd,2,u,sizeof u))goto done;puts("UPDATE advertised 203.0.113.0/24 AS65001");unsigned char w[]={0,4,24,203,0,113,0,0};if(message(fd,2,w,sizeof w))goto done;puts("UPDATE withdrawn 203.0.113.0/24");}else{const unsigned char expected[]={0,0,0,18,0x40,1,1,0,0x40,2,4,2,1,0xfd,0xe9,0x40,3,4,127,0,0,1,24,203,0,113};if(receive(fd,b,&n)!=2||n!=sizeof expected||memcmp(b,expected,n))goto done;puts("RIB install 203.0.113.0/24 via AS65001 (demo)");const unsigned char w[]={0,4,24,203,0,113,0,0};if(receive(fd,b,&n)!=2||n!=sizeof w||memcmp(b,w,n))goto done;puts("RIB remove 203.0.113.0/24 (demo)");}status=0;done:if(fd>=0&&fd!=s)close(fd);close(s);if(status)fprintf(stderr,"Session failed\n");return status;}
