// Reynard OS - freestanding runtime: memory, strings, formatting, maths, RNG.
#include "kernel.h"
typedef long long v2 __attribute__((vector_size(16),aligned(1),may_alias));

void *memcpy(void*d0,const void*s0,size_t n){
  u8*d=d0; const u8*s=s0;
  while(n>=64){ v2 a=*(v2*)s,b=*(v2*)(s+16),c=*(v2*)(s+32),e=*(v2*)(s+48);
    *(v2*)d=a;*(v2*)(d+16)=b;*(v2*)(d+32)=c;*(v2*)(d+48)=e; d+=64;s+=64;n-=64; }
  while(n>=16){*(v2*)d=*(v2*)s;d+=16;s+=16;n-=16;}
  while(n--)*d++=*s++;
  return d0;
}
void *memmove(void*d0,const void*s0,size_t n){
  u8*d=d0; const u8*s=s0;
  if(d<=s||d>=s+n) { if(d+16<=s||d>=s+n) return memcpy(d0,s0,n); while(n--)*d++=*s++; return d0; }
  d+=n;s+=n;
  if((size_t)(d-s)>=16) while(n>=16){d-=16;s-=16;n-=16;*(v2*)d=*(v2*)s;}
  while(n--)*--d=*--s;
  return d0;
}
void *memset(void*d0,int c,size_t n){
  u8*d=d0; u64 q=0x0101010101010101ul*(u8)c; v2 v={(long long)q,(long long)q};
  while(n>=16){*(v2*)d=v;d+=16;n-=16;}
  while(n--)*d++=(u8)c;
  return d0;
}
int memcmp(const void*a0,const void*b0,size_t n){const u8*a=a0,*b=b0;for(;n--;a++,b++)if(*a!=*b)return *a-*b;return 0;}
void fill32(u32*d,u32 c,int n){ u64 q=((u64)c<<32)|c; v2 v={(long long)q,(long long)q};
  while(n>=16){*(v2*)d=v;*(v2*)(d+4)=v;*(v2*)(d+8)=v;*(v2*)(d+12)=v;d+=16;n-=16;}
  while(n>=4){*(v2*)d=v;d+=4;n-=4;} while(n-->0)*d++=c; }
void copy32(u32*d,const u32*s,int n){ if(n>0)memcpy(d,s,(size_t)n*4); }

int strlen(const char*s){int n=0;while(s[n])n++;return n;}
int strcmp(const char*a,const char*b){while(*a&&*a==*b)a++,b++;return (u8)*a-(u8)*b;}
int strncmp(const char*a,const char*b,int n){while(n-->0){if(*a!=*b)return (u8)*a-(u8)*b;if(!*a)return 0;a++;b++;}return 0;}
void strlcpy(char*d,const char*s,int n){if(n<=0)return;while(--n>0&&*s)*d++=*s++;*d=0;}
void strlcat(char*d,const char*s,int n){int l=strlen(d);if(l<n)strlcpy(d+l,s,n-l);}
const char*strchr(const char*s,int c){for(;*s;s++)if(*s==c)return s;return c?NULL:s;}
bool str_ends(const char*s,const char*e){int a=strlen(s),b=strlen(e);return a>=b&&!strcmp(s+a-b,e);}
u64 parse_num(const char*s,const char**end){
  u64 v=0; while(*s==' ')s++;
  if(s[0]=='0'&&(s[1]|32)=='x'){s+=2;for(;;s++){int c=*s|32;int d=*s>='0'&&*s<='9'?*s-'0':c>='a'&&c<='f'?c-'a'+10:-1;if(d<0)break;v=v*16+(u64)d;}}
  else while(*s>='0'&&*s<='9')v=v*10+(u64)(*s++-'0');
  if(end)*end=s; return v;
}
int atoi_(const char*s){while(*s==' ')s++;bool n=*s=='-';if(n||*s=='+')s++;int v=(int)parse_num(s,NULL);return n?-v:v;}

// printf subset: %d %u %x %p %s %c %f with width, precision, '-', '0', 'l'.
int vsnprintf_(char*out,int cap,const char*f,va_list ap){
  int n=0; 
#define PUT(c) do{ if(n<cap-1)out[n]=(char)(c); n++; }while(0)
  for(;*f;f++){
    if(*f!='%'){PUT(*f);continue;}
    f++; bool left=false,zero=false; int width=0,prec=-1,lng=0;
    for(;;f++){ if(*f=='-')left=true; else if(*f=='0')zero=true; else break; }
    if(*f=='*'){width=va_arg(ap,int);f++;} else while(*f>='0'&&*f<='9')width=width*10+*f++-'0';
    if(*f=='.'){f++;prec=0;if(*f=='*'){prec=va_arg(ap,int);f++;}else while(*f>='0'&&*f<='9')prec=prec*10+*f++-'0';}
    while(*f=='l'){lng++;f++;}
    char tmp[72]; const char*s=tmp; int len=0;
    switch(*f){
      case 'd': case 'u': case 'x': case 'p': {
        u64 v; bool neg=false; int base=10;
        if(*f=='d'){s64 sv=lng?va_arg(ap,s64):va_arg(ap,int);neg=sv<0;v=neg?(u64)-sv:(u64)sv;}
        else if(*f=='p'){v=(u64)va_arg(ap,void*);base=16;}
        else {v=lng?va_arg(ap,u64):va_arg(ap,u32);if(*f=='x')base=16;}
        char r[32];int k=0;do{r[k++]="0123456789abcdef"[v%(u64)base];v/=(u64)base;}while(v);
        if(neg)tmp[len++]='-';
        if(zero&&!left)while(len+k<width&&len<40)tmp[len++]='0';
        while(k)tmp[len++]=r[--k];
        break; }
      case 'f': {
        double v=va_arg(ap,double); if(prec<0)prec=6; if(prec>15)prec=15;
        if(v<0){tmp[len++]='-';v=-v;}
        double rd=0.5;for(int i=0;i<prec;i++)rd/=10; v+=rd;
        if(v>1e18)v=1e18;
        u64 ip=(u64)v; double fr=v-(double)ip; char r[32];int k=0;do{r[k++]=(char)('0'+ip%10);ip/=10;}while(ip);
        while(k)tmp[len++]=r[--k];
        if(prec){tmp[len++]='.';for(int i=0;i<prec;i++){fr*=10;int d=(int)fr;if(d>9)d=9;tmp[len++]=(char)('0'+d);fr-=d;}}
        break; }
      case 'c': tmp[len++]=(char)va_arg(ap,int); break;
      case 's': s=va_arg(ap,const char*);if(!s)s="(null)";len=strlen(s);if(prec>=0&&len>prec)len=prec;break;
      case '%': tmp[len++]='%';break;
      default: tmp[len++]='?';if(!*f)f--;break;
    }
    int pad=width-len; if(!left)while(pad-->0)PUT(' ');
    for(int i=0;i<len;i++)PUT(s[i]);
    if(left)while(pad-->0)PUT(' ');
  }
  if(cap>0)out[n<cap?n:cap-1]=0;
  return n;
}
int snprintf_(char*b,int n,const char*f,...){va_list a;va_start(a,f);int r=vsnprintf_(b,n,f,a);va_end(a);return r;}

char klog_buf[16384]; u32 klog_len;
void klog(const char*f,...){
  char b[256];int n=snprintf_(b,sizeof b,"[%5lu.%03lu] ",now_us()/1000000,now_us()/1000%1000);
  va_list a;va_start(a,f);vsnprintf_(b+n,(int)sizeof b-n-1,f,a);va_end(a);strlcat(b,"\n",sizeof b);
  u64 fl=irq_save();
  for(char*p=b;*p;p++){
    for(int i=0;i<2000&&!(inb(0x3FD)&0x20);i++);
    outb(0x3F8,(u8)*p);
    if(klog_len<sizeof klog_buf-1)klog_buf[klog_len++]=*p;
  }
  irq_restore(fl);
}

// ---- maths ---------------------------------------------------------------
double k_floor(double x){ if(x>9e15||x<-9e15)return x; double t=(double)(s64)x; return t>x?t-1:t; }
static double sc(double x,int add){
  double q=k_floor(x/(PI/2)+0.5); double r=x-q*(PI/2),r2=r*r; int k=((int)((s64)q&3)+add)&3; double v;
  if(k&1) v=1-r2/2*(1-r2/12*(1-r2/30*(1-r2/56*(1-r2/90*(1-r2/132)))));
  else v=r*(1-r2/6*(1-r2/20*(1-r2/42*(1-r2/72*(1-r2/110*(1-r2/156))))));
  return k&2?-v:v;
}
double k_sin(double x){return sc(x,0);}
double k_cos(double x){return sc(x,1);}
double k_tan(double x){double c=k_cos(x);return c==0?1e300:k_sin(x)/c;}
double k_exp(double x){
  if(x>709)return 1e308; if(x<-708)return 0;
  double n=k_floor(x/0.693147180559945309+0.5),r=x-n*0.693147180559945309,t=1,s=1;
  for(int i=1;i<14;i++){t*=r/i;s+=t;}
  union{u64 u;double d;}p;p.u=(u64)((s64)n+1023)<<52; return s*p.d;
}
double k_ln(double x){
  if(x<=0)return -1e308;
  union{double d;u64 u;}p;p.d=x;int e=(int)((p.u>>52)&0x7FF)-1023;p.u=(p.u&0xFFFFFFFFFFFFFul)|(1023ul<<52);
  double m=p.d;if(m>1.41421356237){m/=2;e++;}
  double s=(m-1)/(m+1),s2=s*s,t=s,r=0;for(int i=1;i<24;i+=2){r+=t/i;t*=s2;}
  return 2*r+e*0.693147180559945309;
}
double k_pow(double b,double e){
  if(e==k_floor(e)&&e<=1024&&e>=-1024){int n=(int)(e<0?-e:e);double r=1,p=b;while(n){if(n&1)r*=p;p*=p;n>>=1;}return e<0?1/r:r;}
  return b<=0?0:k_exp(e*k_ln(b));
}
double k_atan(double x){
  if(x<0)return -k_atan(-x); if(x>1)return PI/2-k_atan(1/x);
  if(x>0.4142135623)return PI/4+k_atan((x-1)/(x+1));
  double x2=x*x,t=x,r=0;for(int i=1;i<36;i+=4){r+=t/i;t*=x2;r-=t/(i+2);t*=x2;}
  return r;
}
double k_atan2(double y,double x){ if(x>0)return k_atan(y/x); if(x<0)return y>=0?k_atan(y/x)+PI:k_atan(y/x)-PI; return y>0?PI/2:y<0?-PI/2:0; }

static u32 seed=0x9E3779B9;
void rnd_seed(u32 s){seed=s?s:1;}
u32 rnd(void){seed^=seed<<13;seed^=seed>>17;seed^=seed<<5;return seed;}
int rnd_range(int lo,int hi){return lo+(int)(rnd()%(u32)(hi-lo+1));}

// ---- expression evaluator (shared by Calculator and the shell) -----------
typedef struct { const char*p; const char*err; int depth; } Px;
static double p_sum(Px*);
static void ws(Px*x){while(*x->p==' ')x->p++;}
static double p_atom(Px*x){
  ws(x); if(++x->depth>64){x->err="too deep";return 0;}
  double v=0; const char*p=x->p;
  if(*p=='('){x->p++;v=p_sum(x);ws(x);if(*x->p==')')x->p++;else if(!x->err)x->err="missing )";}
  else if(*p=='-'){x->p++;v=-p_atom(x);}
  else if((*p>='0'&&*p<='9')||*p=='.'){
    if(p[0]=='0'&&(p[1]|32)=='x'){v=(double)parse_num(p,&x->p);}
    else{ while(*p>='0'&&*p<='9')v=v*10+(*p++-'0'); if(*p=='.'){p++;double f=.1;while(*p>='0'&&*p<='9'){v+=(*p++-'0')*f;f/=10;}}
      if(*p=='e'&&((p[1]>='0'&&p[1]<='9')||((p[1]=='-'||p[1]=='+')&&p[2]>='0'&&p[2]<='9'))){int e=atoi_(p+1);p++;if(*p=='-'||*p=='+')p++;while(*p>='0'&&*p<='9')p++;v*=k_pow(10,e);}
      x->p=p; }
  } else if(*p>='a'&&*p<='z'){
    char n[8];int k=0;while(*p>='a'&&*p<='z'){if(k<7)n[k++]=*p;p++;}n[k]=0;x->p=p;
    if(!strcmp(n,"pi"))v=PI; else if(!strcmp(n,"e"))v=2.718281828459045; 
    else{ double a=p_atom(x);
      if(!strcmp(n,"sqrt")){if(a<0)x->err="root of negative";else v=__builtin_sqrt(a);}
      else if(!strcmp(n,"sin"))v=k_sin(a); else if(!strcmp(n,"cos"))v=k_cos(a); else if(!strcmp(n,"tan"))v=k_tan(a);
      else if(!strcmp(n,"atan"))v=k_atan(a); else if(!strcmp(n,"exp"))v=k_exp(a); else if(!strcmp(n,"abs"))v=a<0?-a:a;
      else if(!strcmp(n,"ln")||!strcmp(n,"log")){if(a<=0)x->err="log of non-positive";else v=k_ln(a)/(n[1]=='o'?2.302585092994046:1);}
      else x->err="unknown name"; }
  } else x->err=*p?"syntax error":"incomplete";
  ws(x); while(*x->p=='!'){x->p++;double r=1;if(v<0||v>170||v!=k_floor(v))x->err="bad factorial";else for(int i=2;i<=(int)v;i++)r*=i;v=r;ws(x);}
  x->depth--; return v;
}
static double p_pow(Px*x){ ws(x); if(*x->p=='-'){x->p++;return -p_pow(x);} double a=p_atom(x);ws(x);if(*x->p=='^'){x->p++;a=k_pow(a,p_pow(x));}return a;}
static double p_mul(Px*x){double a=p_pow(x);for(;;){ws(x);char c=*x->p;if(c!='*'&&c!='/'&&c!='%')return a;x->p++;double b=p_pow(x);
  if(c=='*')a*=b;else if(b==0){if(!x->err)x->err="divide by zero";return 0;}else if(c=='/')a/=b;else a-=b*k_floor(a/b);}}
static double p_sum(Px*x){double a=p_mul(x);for(;;){ws(x);char c=*x->p;if(c!='+'&&c!='-')return a;x->p++;double b=p_mul(x);a=c=='+'?a+b:a-b;}}
bool eval_expr(const char*s,double*out,const char**err){Px x={s,NULL,0};double v=p_sum(&x);ws(&x);if(!x.err&&*x.p)x.err="syntax error";if(err)*err=x.err;*out=v;return !x.err;}
void fmt_num(char*b,int n,double v){
  double a=v<0?-v:v;
  if(a!=0&&(a>=1e15||a<1e-6)){ int e=(int)k_floor(k_ln(a)/2.302585092994046+1e-12); double m=v/k_pow(10,e); char t[32];snprintf_(t,32,"%.8f",m);int l=strlen(t);while(l&&t[l-1]=='0')t[--l]=0;if(l&&t[l-1]=='.')t[--l]=0;snprintf_(b,n,"%se%d",t,e);return; }
  int digits=1;for(double t=a;t>=10;t/=10)digits++;
  snprintf_(b,n,"%.*f",CLAMP(14-digits,0,10),v);
  if(strchr(b,'.')){int l=strlen(b);while(l&&b[l-1]=='0')b[--l]=0;if(l&&b[l-1]=='.')b[--l]=0;}
  if(!strcmp(b,"-0"))strlcpy(b,"0",n);
}
