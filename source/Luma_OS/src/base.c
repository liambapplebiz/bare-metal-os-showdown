#include "base.h"

void *memcpy(void *dst,const void *src,u32 n) {
    void *out=dst;
    u32 n4=n>>2;
    __asm__ volatile("rep movsl" : "+D"(dst),"+S"(src),"+c"(n4)::"memory");
    n&=3;
    __asm__ volatile("rep movsb" : "+D"(dst),"+S"(src),"+c"(n)::"memory");
    return out;
}
void *memmove(void *dst,const void *src,u32 n) {
    if((u32)dst-(u32)src>=n) return memcpy(dst,src,n);
    while(n) { --n; ((u8*)dst)[n]=((const u8*)src)[n]; }
    return dst;
}
void *memset(void *dst,int c,u32 n) {
    void *out=dst;
    u32 n4=n>>2, value=0x01010101u*(u8)c;
    __asm__ volatile("rep stosl" : "+D"(dst),"+c"(n4):"a"(value):"memory");
    n&=3;
    __asm__ volatile("rep stosb" : "+D"(dst),"+c"(n):"a"(value):"memory");
    return out;
}
int memcmp(const void *a,const void *b,u32 n) {
    const u8 *x=a,*y=b;
    for(u32 i=0;i<n;++i) if(x[i]!=y[i]) return x[i]-y[i];
    return 0;
}
u32 strlen(const char *s) {const char *p=s;while(*p)++p;return (u32)(p-s);}
int strcmp(const char *a,const char *b) {
    while(*a&&*a==*b) {a++;b++;} return (u8)*a-(u8)*b;
}
int strncmp(const char *a,const char *b,u32 n) {
    while(n&&*a&&*a==*b) {a++;b++;n--;} return n?(u8)*a-(u8)*b:0;
}
char *strcpy(char *d,const char *s) { char *p=d;while((*p++=*s++)){}return d; }
static int fold(int a){return (a>='A'&&a<='Z')?a+32:a;}
int stricmp(const char *a,const char *b) {
    while(*a&&fold(*a)==fold(*b)) {a++;b++;} return fold(*a)-fold(*b);
}
void copystr(char *d,const char *s,int cap) {
    if(cap<=0) return;
    while(--cap>0&&*s) *d++=*s++;
    *d=0;
}

int strfmt(char *dst,int cap,const char *fmt,...) {
    if(cap<=0)return 0;
    __builtin_va_list args;
    __builtin_va_start(args,fmt);
    int len=0;
    while(*fmt&&len<cap-1){
        if(*fmt!='%'){dst[len++]=*fmt++;continue;}
        fmt++;
        char pad=*fmt=='0'?'0':' ';
        int width=0;
        while(*fmt>='0'&&*fmt<='9')width=min(4096,width*10+*fmt++-'0');
        if(!*fmt)break;
        char spec=*fmt++;
        char tmp[36],*p=tmp+35;
        *p=0;
        const char *s=NULL;
        if(spec=='s')s=__builtin_va_arg(args,const char *);
        else if(spec=='c')*--p=(char)__builtin_va_arg(args,int);
        else if(spec=='d'||spec=='u'||spec=='x'||spec=='X'){
            u32 num=spec=='d'?(u32)__builtin_va_arg(args,int):__builtin_va_arg(args,u32);
            bool neg=spec=='d'&&(i32)num<0;
            u32 base=(spec=='x'||spec=='X')?16:10;
            if(neg)num=0-num;
            const char *digits=spec=='X'?"0123456789ABCDEF":"0123456789abcdef";
            do{*--p=digits[num%base];num/=base;}while(num);
            if(neg)*--p='-';
        }else *--p=spec;
        if(!s)s=p;
        for(int i=(int)strlen(s);i<width&&len<cap-1;i++)dst[len++]=pad;
        while(*s&&len<cap-1)dst[len++]=*s++;
    }
    __builtin_va_end(args);
    dst[len]=0;
    return len;
}

void debug(const char *s) {
    while(*s){__asm__ volatile("outb %0,$0xe9"::"a"(*s++));}
}
