// Makes the pictures for the pre-rendered room: the room seen from its middle, as six faces of a cube.
// gcc -O3 -fopenmp tools/bake.c -o /tmp/bake -lz -lm && /tmp/bake romfs/gfx
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <math.h>
#include <zlib.h>
typedef struct{float x,y,z,u,v;}V;typedef uint16_t u16;typedef uint8_t u8;
static const char*dir;
static void*lz(const char*n){char p[256];snprintf(p,256,"%s/%s",dir,n);FILE*f=fopen(p,"rb");if(!f){perror(p);exit(1);}fseek(f,0,2);long s=ftell(f)-4;rewind(f);uint32_t raw;fread(&raw,4,1,f);u8*c=malloc(s),*o=malloc(raw);fread(c,1,s,f);fclose(f);uLongf d=raw;if(uncompress(o,&d,c,s))exit(2);free(c);return o;}
static void sz(const char*n,void*d,size_t s){char p[256];snprintf(p,256,"%s/%s",dir,n);uLongf c=compressBound(s);u8*o=malloc(c);compress2(o,&c,d,s,9);FILE*f=fopen(p,"wb");uint32_t r=s;fwrite(&r,4,1,f);fwrite(o,1,c,f);fclose(f);printf("%s %lu\n",n,c);free(o);}
static V*mesh[4];static int cnt[4];static u16*tx[2][4];static const float E[3]={0,1.32f,0};
// N samples across, colour as floats for both sets, and 1 where the sky shows
static void face(int k,int N,float*rgb[2],u8*sky){
	float X[3]={1,0,0},U[3]={0,1,0},F[3]={0,0,-1};if(k<4){static const float S[4]={0,1,0,-1},C[4]={1,0,-1,0};X[0]=C[k];X[2]=S[k];F[0]=S[k];F[2]=-C[k];}else if(k==4){F[1]=1;F[2]=0;U[1]=0;U[2]=1;}else{F[1]=-1;F[2]=0;U[1]=0;U[2]=-1;}
	float*zb=malloc(N*N*4);for(int i=0;i<N*N;i++)zb[i]=1e9;memset(rgb[0],0,N*N*12);memset(rgb[1],0,N*N*12);memset(sky,0,N*N);
	#pragma omp parallel for schedule(dynamic)
	for(int band=0;band<16;band++){int Y0=N*band/16,Y1=N*(band+1)/16;for(int m=0;m<4;m++)for(int t=0;t+2<cnt[m];t+=3){float p[4][5];int n=0;float s[3][5];for(int i=0;i<3;i++){V*v=&mesh[m][t+i];float d[3]={v->x-E[0],v->y-E[1],v->z-E[2]};s[i][0]=d[0]*X[0]+d[1]*X[1]+d[2]*X[2];s[i][1]=d[0]*U[0]+d[1]*U[1]+d[2]*U[2];s[i][2]=d[0]*F[0]+d[1]*F[1]+d[2]*F[2];s[i][3]=v->u;s[i][4]=v->v;}
		for(int i=0;i<3;i++){float*a=s[i],*b=s[(i+1)%3];const float e=.02f;if(a[2]>=e)memcpy(p[n++],a,20);if((a[2]>=e)!=(b[2]>=e)){float f=(e-a[2])/(b[2]-a[2]);for(int j=0;j<5;j++)p[n][j]=a[j]+f*(b[j]-a[j]);n++;}}
		for(int q=0;q+2<n;q++){float*c[3]={p[0],p[q+1],p[q+2]},x[3],y[3],w[3];for(int i=0;i<3;i++){w[i]=1/c[i][2];x[i]=(c[i][0]*w[i]+1)*.5f*N;y[i]=(1-c[i][1]*w[i])*.5f*N;}float A=(x[1]-x[0])*(y[2]-y[0])-(x[2]-x[0])*(y[1]-y[0]);if(fabsf(A)<1e-7f)continue;
			float mx0=fminf(x[0],fminf(x[1],x[2])),mx1=fmaxf(x[0],fmaxf(x[1],x[2])),my0=fminf(y[0],fminf(y[1],y[2])),my1=fmaxf(y[0],fmaxf(y[1],y[2]));if(mx1<0||mx0>N||my1<Y0||my0>Y1)continue;int x0=mx0<0?0:mx0,x1=mx1>N-1?N:ceilf(mx1),y0=my0<Y0?Y0:my0,y1=my1>Y1?Y1:ceilf(my1);
			for(int j=y0;j<y1;j++)for(int i=x0;i<x1;i++){float px=i+.5f,py=j+.5f,g[3];g[0]=((x[1]-px)*(y[2]-py)-(x[2]-px)*(y[1]-py))/A;g[1]=((x[2]-px)*(y[0]-py)-(x[0]-px)*(y[2]-py))/A;g[2]=1-g[0]-g[1];if(g[0]<0||g[1]<0||g[2]<0)continue;float iw=g[0]*w[0]+g[1]*w[1]+g[2]*w[2],z=1/iw;int o=j*N+i;if(z>zb[o])continue;zb[o]=z;
				float u=0,v=0;for(int a=0;a<3;a++){u+=g[a]*w[a]*c[a][3];v+=g[a]*w[a]*c[a][4];}u=u*z*1024-.5f;v=v*z*1024-.5f;int a=floorf(u),b=floorf(v);float fu=u-a,fv=v-b;
				for(int l=0;l<2;l++){float r[3]={0};for(int q2=0;q2<4;q2++){int X2=a+(q2&1),Y2=b+(q2>>1);X2=X2<0?0:X2>1023?1023:X2;Y2=Y2<0?0:Y2>1023?1023:Y2;float k2=((q2&1)?fu:1-fu)*((q2>>1)?fv:1-fv);u16 c2=tx[l][m][Y2*1024+X2];r[0]+=k2*(c2>>11)/31;r[1]+=k2*(c2>>5&63)/63;r[2]+=k2*(c2&31)/31;}memcpy(rgb[l]+o*3,r,12);}
				float wz=E[2]+z*(F[2]+X[2]*(2*px/N-1)+U[2]*(1-2*py/N));sky[o]=wz<-2.262f;}}}}
	free(zb);}
int main(int c,char**v){dir=v[1];u8*d=lz("room.bin");uint32_t o=4;const char*g[4]={"shell","walls","a","b"};for(int i=0;i<4;i++){uint32_t n;memcpy(&n,d+o,4);o+=4;mesh[i]=(V*)(d+o);cnt[i]=n;o+=n*20;char p[32];for(int l=0;l<2;l++){snprintf(p,32,l?"%s_d.tex":"%s.tex",g[i]);tx[l][i]=lz(p);}}
	enum{S=2048};float*rgb[2]={malloc(S*S*12),malloc(S*S*12)};u8*sky=malloc(S*S);u16*out=malloc(2048*1024),*cap[2]={calloc(1024,1024),calloc(1024,1024)};
	for(int k=0;k<6;k++){int M=k<4?1024:512;face(k,M*2,rgb,sky);int ns=0;for(int l=0;l<2;l++){u16*D=k<4?out:cap[l]+(k-4)*512*512;for(int y=0;y<M;y++)for(int x=0;x<M;x++){float r[3]={0};int s=0;for(int q=0;q<4;q++){int at=(y*2+(q>>1))*M*2+x*2+(q&1);for(int a=0;a<3;a++)r[a]+=rgb[l][at*3+a]/4;s+=sky[at];}
			static const float B[4]={-.25f,.25f,.5f,0};float e=B[(y&1)*2+(x&1)]*.5f;int R=r[0]*31+.5f+e,G=r[1]*(k?63:31)+.5f+e,Z=r[2]*31+.5f+e,mg=k?63:31;R=R<0?0:R>31?31:R;G=G<0?0:G>mg?mg:G;Z=Z<0?0:Z>31?31:Z;D[y*M+x]=k?R<<11|G<<5|Z:R<<11|G<<6|Z<<1|(s<2);ns+=s>=2;}
			if(k<4){char p[32];snprintf(p,32,"pre%d%s.tex",k,l?"_d":"");sz(p,out,1024*1024*2);FILE*f=fopen(l?"/tmp/pd.raw":"/tmp/pn.raw",k?"ab":"wb");fwrite(out,2,1024*1024,f);fclose(f);}}printf("face %d sky %d\n",k,ns/2);}
	sz("pre4.tex",cap[0],1024*1024);sz("pre4_d.tex",cap[1],1024*1024);return 0;}
