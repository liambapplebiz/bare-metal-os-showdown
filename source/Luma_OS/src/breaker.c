#include "ui.h"

/* Coordinates stay in the same playfield on a window resize, including
   during a shot. The status bar and input hints are always in screen px. */
enum {
    W = 540, H = 420, HUD = 52, BAT_Y = 362, R = 6,
    ROWS = 6, COLS = 10, BX = 22, BY = 20, BW = 46, BH = 19,
    DX = 50, DY = 24, BOOST_MS = 8000
};
enum { READY, PLAY, PAUSED, LOST, WON };
enum { NONE, WIDE, FIRE };

typedef struct { float x, y; } Point;
typedef struct { Point p, v; int time; u32 color; } Spark;
typedef struct { Point p; int kind; } Drop;
typedef struct { Point p; int time, points; } Label;

/* A set bit marks a reinforced brick. Remove the bright inlay first.
   Patterns below are symmetric around the center of the field. */
static const u16 patterns[][ROWS] = {
    { 0, 0, 0, 0, 0, 0 },
    { 0x0cc, 0x132, 0x201, 0, 0, 0 },
    { 0x201, 0x102, 0x084, 0x048, 0x030, 0 },
    { 0x1fe, 0x102, 0x132, 0x132, 0x102, 0x1fe }
};

static const u32 colors[ROWS][2] = {
    { 0xff587d, 0xff835d }, { 0xff9c4c, 0xffd762 },
    { 0x34dcb2, 0x7ce590 }, { 0x2aaeff, 0x49ebf5 },
    { 0x7466ff, 0x5696ff }, { 0xdc6aff, 0xa575ff }
};

static struct {
    int state, lives, score, best, stage, remaining, broken, chain;
    u8 brick[ROWS][COLS];
    float bat;
    Point ball, dir;
    Point trail[14];
    int trailCount, trailTime, boost, boostTime, hitTime;
    Spark sparks[64];
    Label labels[6];
    Drop drops[4];
    int nextSpark, nextLabel;
    u32 seed, last, clock;
    bool held[256];
} g;

static float limit(float x, float a, float b) { return x < a ? a : x > b ? b : x; }
static int half_bat(void) { return (g.boost == WIDE ? 75 : 51) - 3*g.stage; }
static u32 brick_color(int r, int c) { return mix(colors[r][0],colors[r][1],c*255/(COLS-1)); }
static u32 boost_color(int kind) { return kind == WIDE ? 0x61f9de : 0xffbb58; }

static void move_bat(float x) {
    int half = half_bat();
    g.bat = limit(x,half,W-half);
    if (g.state == READY) g.ball = (Point){g.bat,BAT_Y-R-1};
}

static void serve(void) {
    g.state = READY;
    g.trailCount = g.trailTime = g.chain = g.hitTime = 0;
    g.boost = g.boostTime = 0;
    memset(g.drops,0,sizeof(g.drops));
    memset(g.sparks,0,sizeof(g.sparks));
    memset(g.labels,0,sizeof(g.labels));
    move_bat(W/2);
}

static void level(int stage) {
    g.stage = stage;
    g.remaining = g.broken = 0;
    for (int r=0;r<ROWS;r++) for (int c=0;c<COLS;c++) {
        int hp = 1 + ((patterns[stage][r] >> c) & 1);
        int edge = min(c,COLS-1-c);
        if (stage == 1 && edge + r < 2) hp = 0;
        if (stage == 2 && edge < r-1) hp = 0;
        if (stage == 3 && !edge && r>0 && r<ROWS-1) hp = 0;
        g.brick[r][c] = hp;
        if (hp) ++g.remaining;
    }
    serve();
}

static void reset(void) {
    g.lives = 3;
    g.score = 0;
    g.seed = 0x8432;
    level(0);
}

static void award(int points) {
    g.score += points;
    g.best = max(g.score,g.best);
}

static void action(void) {
    if (g.state == PLAY) { g.state = PAUSED; return; }
    if (g.state == LOST || g.state == WON) reset();
    if (g.state == READY) {
        g.dir = (Point){g.bat > W/2 ? -0.48f : 0.48f,-0.8772685f};
        sound_tone(587,42);
    }
    g.state = PLAY;
    g.last = millis();
}

static u32 random_bits(u32 *state) {
    u32 x = *state;
    x ^= x<<13; x ^= x>>17; x ^= x<<5;
    return *state = x;
}

static void burst(Point p, u32 color, int count) {
    while (count--) {
        Spark *s = &g.sparks[g.nextSpark];
        g.nextSpark = (g.nextSpark+1)%ARRAY_LEN(g.sparks);
        u32 z = random_bits(&g.seed);
        s->p = p;
        s->v = (Point){ (int)(z&255)-128, (int)((z>>8)&255)-156 };
        s->time = 200 + (z>>24);
        s->color = mix(color,WHITE,(z>>16)&127);
    }
}

static void reward(Point p) {
    for (int i=0;i<ARRAY_LEN(g.drops);i++) if (!g.drops[i].kind) {
        g.drops[i] = (Drop){p, (g.broken/5)&1 ? WIDE : FIRE};
        break;
    }
}

static void hit(int r, int c) {
    static const int pitch[] = {587,659,740,880,988,1175,1319,1480};
    Point p = {BX+c*DX+BW/2, BY+r*DY+BH*0.5f};
    if (g.boost == FIRE) g.brick[r][c] = 0;
    else --g.brick[r][c];
    bool cracked = g.brick[r][c] != 0;
    burst(g.ball,brick_color(r,c),cracked ? 4 : 10);
    int points = cracked ? 5 : 10 * min(8,++g.chain);
    award(points);
    g.labels[g.nextLabel] = (Label){p,540,points};
    g.nextLabel = (g.nextLabel+1)%ARRAY_LEN(g.labels);
    sound_tone(cracked ? 494 : pitch[min(g.chain-1,7)],45);
    if (cracked) return;
    ++g.broken;
    if (!--g.remaining) {
        award(250);
        sound_tone(1760,185);
        if (g.stage+1 == ARRAY_LEN(patterns)) g.state = WON;
        else {
            g.lives = min(3,g.lives+1);
            level(g.stage+1);
        }
    } else if (g.broken%5 == 0) reward(p);
}

/* Find the closest point on each brick to the ball. At a corner the
   shallower penetration decides the face, keeping the shot playable. */
static void collide(Point prev) {
    if (g.ball.y > BY+(ROWS-1)*DY+BH+R) return;
    for (int r=0;r<ROWS;r++) {
        int t = BY+r*DY, b = t+BH;
        if (g.ball.y < t-R || g.ball.y > b+R) continue;
        for (int c=0;c<COLS;c++) {
            if (!g.brick[r][c]) continue;
            int l = BX+c*DX, right = l+BW;
            float dx = g.ball.x-limit(g.ball.x,l,right);
            float dy = g.ball.y-limit(g.ball.y,t,b);
            if (dx*dx+dy*dy > R*R || dx*g.dir.x+dy*g.dir.y >= 0) continue;
            if (g.boost != FIRE) {
                bool side = dx*dx > dy*dy;
                if ((side && dx*g.dir.x >= 0) || (!side && dy*g.dir.y >= 0)) side = !side;
                if (side) g.dir.x = -g.dir.x;
                else g.dir.y = -g.dir.y;
                g.ball = prev;
            }
            hit(r,c);
            if (g.boost != FIRE || g.state != PLAY) return;
        }
    }
}

static void animate(int ms, float dt) {
    for (int i=0;i<ARRAY_LEN(g.sparks);i++) {
        Spark *s = &g.sparks[i];
        if (s->time <= 0) continue;
        s->time -= ms;
        s->p.x += s->v.x*dt;
        s->p.y += s->v.y*dt;
        s->v.y += 450*dt;
    }
    for (int i=0;i<ARRAY_LEN(g.labels);i++)
        if (g.labels[i].time>0) g.labels[i].time -= ms;
    if (g.hitTime>0) g.hitTime -= ms;
    if (g.boost && (g.boostTime -= ms)<=0) g.boost = NONE;
    for (int i=0;i<ARRAY_LEN(g.drops);i++) {
        Drop *d = &g.drops[i];
        if (!d->kind) continue;
        d->p.y += 137*dt;
        if (d->p.y >= BAT_Y-8 && d->p.y <= BAT_Y+14 &&
            d->p.x >= g.bat-half_bat()-10 && d->p.x <= g.bat+half_bat()+10) {
            g.boost = d->kind;
            g.boostTime = BOOST_MS;
            move_bat(g.bat);
            burst(d->p,boost_color(d->kind),16);
            sound_tone(1568,100);
            d->kind = NONE;
        } else if (d->p.y > BAT_Y+16) d->kind = NONE;
    }
}

/* The last few bricks have a small angular margin for error. Reward
   near misses without changing which side of the paddle sent the shot. */
static float aim(float vx) {
    if (g.remaining>4) return vx;
    float best = vx, margin = 0.12f;
    for (int r=0;r<ROWS;r++) for (int c=0;c<COLS;c++) {
        if (!g.brick[r][c]) continue;
        float dx = BX+c*DX+BW/2-g.ball.x;
        float dy = BAT_Y-R-(BY+r*DY+BH/2);
        float target = dx/fsqrt(dx*dx+dy*dy);
        if (vx*target<=0 || target>0.91f || target< -0.91f) continue;
        float error = vx>target ? vx-target : target-vx;
        if (error<margin) { margin = error; best = target; }
    }
    return best;
}

/* Integrate in <=5 ms slices, a maximum of two pixels per collision test. */
static void step(int ms) {
    float dt = ms*0.001f;
    if (g.state != PLAY && g.state != READY) return;
    int way = (g.held[KEY_RIGHT] || g.held[0x20]) - (g.held[KEY_LEFT] || g.held[0x1e]);
    if (way) move_bat(g.bat+way*435*dt);
    if (g.state != PLAY) return;
    animate(ms,dt);
    if ((g.trailTime += ms) >= 10) {
        g.trailTime -= 10;
        g.trailCount = min(g.trailCount+1,ARRAY_LEN(g.trail));
        for (int i=g.trailCount-1;i>0;i--) g.trail[i] = g.trail[i-1];
        g.trail[0] = g.ball;
    }
    float distance = (257+22*g.stage+min(72,g.broken*2))*dt;
    Point prev = g.ball;
    g.ball.x += distance*g.dir.x;
    g.ball.y += distance*g.dir.y;
    if (g.ball.x < R || g.ball.x > W-R) {
        g.ball.x = limit(g.ball.x,R,W-R);
        g.dir.x = -g.dir.x;
        sound_tone(330,15);
    }
    if (g.ball.y < R) {
        g.ball.y = R;
        g.dir.y = -g.dir.y;
        sound_tone(330,15);
    }
    if (g.dir.y>0 && prev.y<=BAT_Y-R && g.ball.y>=BAT_Y-R) {
        float offset = (g.ball.x-g.bat)/(half_bat()+R);
        if (offset>=-1 && offset<=1) {
            /* Aim with the edges. A tiny minimum angle avoids vertical loops. */
            float vx = offset*0.88f;
            if (vx>-0.085f && vx<0.085f) vx = g.dir.x<0 ? -0.085f : 0.085f;
            vx = aim(vx);
            g.dir = (Point){vx,-fsqrt(1-vx*vx)};
            g.ball.y = BAT_Y-R;
            g.chain = 0;
            g.hitTime = 125;
            burst(g.ball,0x69ecff,6);
            sound_tone(440,34);
        }
    }
    if (g.ball.y > BAT_Y+25) {
        if (--g.lives) serve();
        else g.state = LOST;
        sound_tone(165,170);
        return;
    }
    collide(prev);
}

void breaker_tick(u32 now, bool active) {
    u32 elapsed = now-g.last;
    if ((i32)elapsed<0) { g.last = now; return; }
    if (!active || g.state == PAUSED || g.state == WON || g.state == LOST) {
        if (!active && g.state == PLAY) { g.state = PAUSED; redraw(); }
        g.last = now;
        return;
    }
    if (elapsed < (g.state == READY && !(g.held[KEY_LEFT] || g.held[KEY_RIGHT] ||
                                         g.held[0x1e] || g.held[0x20]) ? 65u : 20u)) return;
    g.last = now;
    int dt = elapsed>90 ? 90 : (int)elapsed;
    g.clock = (g.clock+dt)%60000;
    while (dt>0) {
        int ms = min(dt,5);
        step(ms);
        dt -= ms;
    }
    redraw();
}

void breaker_event(const Input *e,int w,int h) {
    (void)h;
    if (e->type == APP_OPEN) {
        reset();
        g.last = millis();
    } else if (e->type == APP_BLUR || e->type == APP_FOCUS) {
        if (e->type == APP_BLUR && g.state == PLAY) g.state = PAUSED;
        memset(g.held,0,sizeof(g.held));
        g.last = millis();
    } else if (e->type == APP_MOVE && e->y>=HUD &&
               (g.state == PLAY || (g.state == READY && (e->buttons&1)))) {
        move_bat(e->x*(float)W/w);
    } else if (e->type == APP_DOWN && e->button == 1) {
        if (inside(e->x,e->y,w-52,10,32,32)) reset();
        else if (inside(e->x,e->y,w-92,10,32,32)) action();
        else if (e->y>=HUD && g.state!=PLAY) action();
    } else if (e->type == EV_UP && (unsigned)e->key<256) {
        g.held[e->key] = false;
    } else if (e->type == EV_KEY && (unsigned)e->key<256 && !g.held[e->key]) {
        if (e->mods&(MOD_CTRL | MOD_ALT | MOD_SUPER)) return;
        g.held[e->key] = true;
        if (g.state==READY || g.state==PLAY) {
            if (e->key==KEY_LEFT || e->key==0x1e) move_bat(g.bat-6);
            if (e->key==KEY_RIGHT || e->key==0x20) move_bat(g.bat+6);
        }
        if (e->key == KEY_SPACE || e->key == KEY_ENTER) action();
        if (e->key == KEY_ESC && g.state == PLAY) action();
        if (e->ch == 'r' || e->ch == 'R') reset();
        if ((e->ch == 'p' || e->ch == 'P') && (g.state == PLAY || g.state == PAUSED)) action();
    }
}

typedef struct { int w,h; } View;
static int sx(View v, float x) { return iround(x*v.w/W); }
static int sy(View v, float y) { return HUD + iround(y*v.h/H); }
static int size(View v, float n) { return max(1,iround(n*v.h/H)); }

/* A ridge is a continuous silhouette. Tint each face by its aspect
   relative to the sun and let the next layer cover the baseline. */
typedef struct { int x,y; } Peak;
static void ridge(View v, const Peak *path, int count, int floor, u32 dark, u32 light) {
    int bottom = sy(v,floor);
    for (int i=1;i<count;i++) {
        Peak a = path[i-1], b = path[i];
        int x0 = sx(v,a.x), x1 = sx(v,b.x), y0 = sy(v,a.y), y1 = sy(v,b.y);
        bool lit = ((a.x+b.x)<W) == (y1>y0);
        u32 c = lit ? light : dark;
        for (int x=x0; x<x1; x++) {
            int y = y0+(x-x0)*(y1-y0)/(x1-x0);
            rect(x,y,1,bottom-y,c);
        }
    }
}

static void sky(View v) {
    static const Peak far[] = {
        {0,235},{29,255},{64,237},{75,241},{109,213},{118,222},{124,224},
        {146,246},{160,237},{181,256},{198,248},{223,268},{234,266},
        {261,282},{283,279},{309,265},{319,268},{360,238},{372,246},
        {386,233},{396,236},{420,210},{444,232},{454,230},{483,248},
        {507,223},{540,241}
    };
    static const Peak near[] = {
        {0,250},{24,241},{55,265},{73,258},{102,278},{125,261},
        {157,281},{177,276},{193,288},{218,285},{255,299},{291,303},
        {326,291},{364,279},{382,282},{398,270},{414,276},{462,241},
        {485,260},{512,255},{540,232}
    };
    static const Peak shore[] = {
        {0,272},{43,281},{69,295},{112,299},{157,314},{235,323},
        {335,318},{418,300},{461,297},{501,280},{540,275}
    };
    int mid = sy(v,149), horizon = sy(v,296), base = sy(v,330);
    gradient(0,HUD,v.w,mid-HUD,0x0c0f29,0x231e51);
    gradient(0,mid,v.w,horizon-mid,0x231e51,0xb55186);
    rect(0,horizon,v.w,base-horizon,0xb55186);
    gradient(0,base,v.w,v.h+HUD-base,0x151332,0x0b1027);

    u32 seed = 0x4fca3cb;
    for (int i=0;i<113;i++) {
        u32 z = random_bits(&seed);
        int x = z%v.w, y = sy(v,4+(z>>16)%250);
        int phase = ((int)g.clock/10+i*71)%200;
        u32 c = mix(0x886eba,0xfff2f5,abs(100-phase)*2);
        if (i%8==0) {
            int r = size(v,2);
            rect(x-r,y,2*r+1,1,c);
            rect(x,y-r,1,2*r+1,c);
            pixel(x,y,WHITE);
        } else if (i%4==0) rect(x,y,2,2,c);
        else pixel(x,y,c);
    }
    int cx = v.w/2, cy = sy(v,259), r = size(v,44);
    for (int i=7;i>0;i--) {
        int a = r + size(v,7*i);
        roundblend(cx-a,cy-a,2*a,2*a,a,0xff6c86,12);
    }
    for (int i=-r;i<=r;i++) {
        int y = (i+r)*88/(2*r);
        if (y>=32 && (y-32)%8 < 1+(y-32)/16) continue;
        int half = iround(fsqrt((float)(r*r-i*i)));
        rect(cx-half,cy+i,2*half+1,1,mix(0xffd885,0xff5485,y*255/88));
    }
    ridge(v,far,ARRAY_LEN(far),305,0x513075,0x78448f);
    ridge(v,near,ARRAY_LEN(near),325,0x2a2057,0x3b2869);
    ridge(v,shore,ARRAY_LEN(shore),330,0x151332,0x151332);
    /* Fir trees fall away toward the valley. */
    for (int i=0;i<84;i++) {
        u32 z = random_bits(&seed);
        int edge = z%148;
        int x = sx(v,(i&1)? edge : W-edge);
        int y = sy(v,284+edge/4), h = size(v,(9+(z>>8)%28)*(190-edge)/190);
        int a = max(2,h/5);
        triangle(x-a,y,x,y-h,x+a,y,0x151332);
        triangle(x-a-2,y+4,x,y-h*2/3,x+a+2,y+4,0x151332);
    }
}

static void bricks(View v) {
    int radius = size(v,5);
    for (int r=0;r<ROWS;r++) for (int c=0;c<COLS;c++) {
        int hp = g.brick[r][c];
        if (!hp) continue;
        int x = sx(v,BX+c*DX), y = sy(v,BY+r*DY);
        int w = sx(v,BX+c*DX+BW)-x, h = sy(v,BY+r*DY+BH)-y;
        u32 color = brick_color(r,c);
        roundrect(x,y+size(v,2),w,h,radius,mix(color,0x110c2b,140));
        roundgrad(x,y,w,h,radius,mix(color,WHITE,50),mix(color,0x180645,24));
        rect(x+radius,y+1,w-2*radius,1,mix(color,WHITE,126));
        if (hp==2) {
            int cx = x+w/2, cy = y+h/2, a = size(v,5);
            triangle(cx-a,cy,cx,cy-a,cx+a,cy,WHITE);
            triangle(cx-a,cy,cx,cy+a,cx+a,cy,mix(color,WHITE,155));
        }
    }
}

static void capsule(View v, Drop d) {
    int x = sx(v,d.p.x), y = sy(v,d.p.y), r = size(v,9), a = size(v,14);
    u32 c = boost_color(d.kind);
    roundrect(x-a-2,y-r-2,2*a+4,2*r+4,r+2,0x17132e);
    roundgrad(x-a,y-r,2*a,2*r,r,mix(c,WHITE,75),c);
    int k = size(v,4);
    if (d.kind==WIDE) {
        for (int j=-1;j<=1;j+=2) {
            line(x+j*2*k,y,x+j*k,y-k,2,NAVY);
            line(x+j*2*k,y,x+j*k,y+k,2,NAVY);
        }
    } else {
        triangle(x+k,y-k-2,x-k-1,y+1,x+1,y+1,NAVY);
        triangle(x-k,y+k+2,x+k+1,y-1,x-1,y-1,NAVY);
    }
}

static void actors(View v) {
    for (int i=0;i<ARRAY_LEN(g.drops);i++) if (g.drops[i].kind) capsule(v,g.drops[i]);
    int x = sx(v,g.bat-half_bat()), y = sy(v,BAT_Y);
    int w = sx(v,g.bat+half_bat())-x, h = size(v,12), r = h/2;
    u32 c = g.boost==WIDE ? 0x43ffc9 : 0x36cdff;
    for (int i=3;i>0;i--) {
        int a = size(v,i*3);
        roundblend(x-a,y-a,w+2*a,h+2*a,r+a,c,13+max(0,g.hitTime)/4);
    }
    roundrect(x,y+size(v,2),w,h,r,0x13619e);
    roundgrad(x,y,w,h,r,mix(c,WHITE,140),c);
    rect(x+r,y+1,w-2*r,1,WHITE);
    if (g.state != LOST) {
        int bx = sx(v,g.ball.x), by = sy(v,g.ball.y), a = size(v,R);
        c = g.boost==FIRE ? 0xff9848 : 0x69d7ff;
        for (int i=g.trailCount-1;i>=0;i--) {
            int b = max(1,a*(15-i)/15);
            int tx = sx(v,g.trail[i].x), ty = sy(v,g.trail[i].y);
            roundblend(tx-b,ty-b,2*b,2*b,b,c,115-i*8);
        }
        int pulse = g.state==READY ? abs((int)(g.clock%1500)-750)/160 : 0;
        for (int i=3;i>0;i--) {
            int b = a+size(v,i*3+pulse);
            roundblend(bx-b,by-b,2*b,2*b,b,c,26+19*(3-i));
        }
        disc(bx,by,a+1,c);
        disc(bx,by,a,WHITE);
    }
    for (int i=0;i<ARRAY_LEN(g.sparks);i++) {
        const Spark *s = &g.sparks[i];
        if (s->time<=0) continue;
        int a = size(v,1+s->time/140);
        blend(sx(v,s->p.x),sy(v,s->p.y),a,a,s->color,min(255,s->time*2));
    }
    for (int i=0;i<ARRAY_LEN(g.labels);i++) {
        const Label *l = &g.labels[i];
        if (l->time<=0) continue;
        char score[10];
        strfmt(score,sizeof(score),"+%d",l->points);
        int lx = sx(v,l->p.x), ly = max(HUD+3,sy(v,l->p.y-(540-l->time)/19)-7);
        text_center(lx,ly+1,score,14,BOLD,NAVY);
        text_center(lx,ly,score,14,BOLD,WHITE);
    }
}

static void hud(int w) {
    char s[16];
    rect(0,0,w,HUD,0x12162f);
    rect(0,HUD-1,w,1,0x303358);
    text(20,19,"Score",14,BOLD,0xb8c4e3);
    strfmt(s,sizeof(s),"%06d",g.score);
    text(20+measure("Score",14,BOLD)+9,16,s,20,BOLD,WHITE);
    int levelX = (w-100)*45/100;
    text(levelX,19,"Level",14,BOLD,0xb8c4e3);
    strfmt(s,sizeof(s),"%02d",g.stage+1);
    text(levelX+measure("Level",14,BOLD)+9,16,s,20,BOLD,0x8be5ff);
    for (int i=0;i<3;i++) {
        int x = (w-100)*80/100 + (i-1)*23;
        u32 color = i<g.lives ? 0xff678b : 0x42435f;
        disc(x-4,24,4,color);
        disc(x+4,24,4,color);
        triangle(x-8,25,x+8,25,x,34,color);
    }
    for (int i=0;i<2;i++) {
        int x = w-92+i*40;
        u32 bg = hover(x,10,32,32) ? 0x3b426b : 0x252b4a;
        roundrect(x,10,32,32,8,bg);
        if (i) {
            ring(x+16,26,7,2,WHITE);
            rect(x+6,16,9,10,bg);
            triangle(x+9,19,x+16,15,x+16,23,WHITE);
        } else if (g.state==PLAY) {
            roundrect(x+11,19,4,14,2,WHITE);
            roundrect(x+18,19,4,14,2,WHITE);
        } else triangle(x+12,18,x+12,34,x+24,26,WHITE);
    }
}

static void footer(int w,int h) {
    int cy = h-21;
    if (g.state == PLAY && g.boost) {
        u32 c = boost_color(g.boost);
        text_right(w/2-8,cy-7,g.boost == WIDE ? "Wide paddle" : "Fireball",14,BOLD,c);
        roundrect(w/2+4,cy-3,94,6,3,0x292c4d);
        int fill = 94*g.boostTime/BOOST_MS;
        if (fill>0) roundrect(w/2+4,cy-3,fill,6,min(3,fill/2),c);
        return;
    }
    const char *before = g.state==READY ? "Click or press" : "Mouse or arrows to move";
    const char *after = g.state==READY ? "to launch" : "to pause";
    int l = measure(before,14,REG), r = measure(after,14,REG);
    int key = measure("Space",13,BOLD)+16;
    int gap = g.state == READY ? 7 : 23;
    int x = (w-l-r-key-7-gap)/2;
    text(x,cy-7,before,14,REG,0xdce2ff);
    x += l+gap;
    roundrect(x,cy-11,key,23,6,0x242c4a);
    outline(x,cy-11,key,23,6,0x566183);
    text_center(x+key/2,cy-6,"Space",13,BOLD,WHITE);
    text(x+key+7,cy-7,after,14,REG,0xdce2ff);
}

void breaker_draw(int w, int h) {
    View v = {w,h-HUD};
    sky(v);
    bricks(v);
    actors(v);
    if (g.state==PLAY || g.state==READY) footer(w,h);
    else {
        bool paused = g.state==PAUSED;
        int cx = w/2, cy = HUD+(h-HUD)/2;
        char score[80];
        blend(0,HUD,w,h-HUD,0x050822,132);
        roundrect(cx-147,cy-62,294,132,16,0x11162f);
        outline(cx-147,cy-62,294,132,16,0x495582);
        text_center(cx,cy-43,paused ? "Paused" : g.state==WON ? "All levels clear" : "Game over",26,BOLD,WHITE);
        strfmt(score,sizeof(score),"Score %d     Best %d",g.score,g.best);
        text_center(cx,cy-3,score,15,BOLD,0x92e7fe);
        text_center(cx,cy+28,paused ? "Click or press Space to resume" :
                    "Click or press Space to play again",14,REG,0xdce2ff);
    }
    hud(w);
}
