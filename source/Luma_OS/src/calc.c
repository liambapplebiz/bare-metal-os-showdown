#include "ui.h"

/* The shell and the keypad share this reader. Bound recursion even for pasted
   expressions and keep intermediate values well inside the x87 range. */
typedef long double Number;
typedef struct {
    const char *p;
    const char *error;
} Reader;

static bool digit(int c) { return c >= '0' && c <= '9'; }
static bool op(int c) { return c == '+' || c == '-' || c == '*' || c == '/'; }
static bool space(int c) { return c == ' ' || (c >= 9 && c <= 13); }
static Number magnitude(Number x) { return x < 0 ? -x : x; }

static int peek(Reader *r) {
    while (space(*r->p)) r->p++;
    return *r->p;
}

static Number fail(Reader *r, const char *why) {
    if (!r->error) r->error = why;
    return 0;
}

static Number bounded(Reader *r, Number n) {
    if (n != 0 && (magnitude(n) >= 1e100L || magnitude(n) < 1e-100L))
        return fail(r, "Out of range");
    return n;
}

static Number number(Reader *r) {
    Number n = 0;
    bool dot = false;
    int digits = 0, power = 0;
    while (digit(*r->p) || (*r->p == '.' && !dot)) {
        if (*r->p == '.') dot = true;
        else {
            if (++digits > 128) return fail(r, "Number too long");
            n = 10*n + (*r->p - '0');
            if (dot) power--;
        }
        r->p++;
    }
    if (!digits) return fail(r, "Expected a number");
    if (*r->p == 'e' || *r->p == 'E') {
        r->p++;
        bool negative = *r->p == '-';
        if (negative || *r->p == '+') r->p++;
        if (!digit(*r->p)) return fail(r, "Missing exponent");
        int exp = 0;
        while (digit(*r->p)) {
            exp = exp*10 + (*r->p++ - '0');
            if (exp > 256) return fail(r, "Out of range");
        }
        power += negative ? -exp : exp;
    }
    for (; power > 0; power--) n *= 10;
    for (; power < 0; power++) n /= 10;
    return bounded(r, n);
}

static Number sum(Reader *r, int depth);

static Number factor(Reader *r, int depth) {
    bool negative = false;
    while (peek(r) == '+' || *r->p == '-') {
        if (*r->p++ == '-') negative = !negative;
    }
    Number n;
    if (peek(r) == '(') {
        if (depth >= 24) return fail(r, "Too many parentheses");
        r->p++;
        n = sum(r, depth+1);
        if (peek(r) != ')') return fail(r, "Missing )");
        r->p++;
    } else n = number(r);
    while (peek(r) == '%') {
        r->p++;
        n = bounded(r, n / 100);
    }
    return negative ? -n : n;
}

static Number product(Reader *r, int depth) {
    Number n = factor(r, depth);
    while (!r->error && (peek(r) == '*' || *r->p == '/')) {
        char c = *r->p++;
        Number f = factor(r, depth);
        if (c == '/' && f == 0) return fail(r, "Cannot divide by zero");
        n = bounded(r, c == '/' ? n/f : n*f);
    }
    return n;
}

static Number sum(Reader *r, int depth) {
    Number n = product(r, depth);
    while (!r->error && (peek(r) == '+' || *r->p == '-')) {
        char c = *r->p++;
        Number f = product(r, depth);
        Number result = c == '+' ? n+f : n-f;
        /* Suppress sub-unit cancellation noise in decimal fractions, without
           erasing exactly representable differences between large integers. */
        n = magnitude(result)<1 && magnitude(result)<magnitude(n)*1e-18L ? 0 : bounded(r,result);
    }
    return n;
}

/* Round once to 15 significant digits, then place the point. Scientific
   notation is also valid input so a large answer can start the next sum. */
static void format_number(char *dst, Number n) {
    if (n == 0) { strcpy(dst, "0"); return; }
    if (n < 0) { *dst++ = '-'; n = -n; }
    int exponent = 0;
    while (n >= 10) { n /= 10; exponent++; }
    while (n < 1) { n *= 10; exponent--; }
    char d[15];
    int length = ARRAY_LEN(d);
    for (int i = 0; i < length; ++i) {
        int whole = (int)n;
        d[i] = '0' + whole;
        n = (n-whole)*10;
    }
    if (n >= 5) {
        int i = length-1;
        while (i >= 0 && d[i] == '9') d[i--] = '0';
        if (i < 0) { d[0] = '1'; exponent++; }
        else d[i]++;
    }
    while (length > 1 && d[length-1] == '0') length--;
    bool scientific = exponent < -6 || exponent >= 15;
    int point = scientific ? 1 : exponent+1;
    if (point <= 0) *dst++ = '0';
    for (int i = min(0, point); i < max(point, length); i++) {
        if (i == point) *dst++ = '.';
        *dst++ = (i < 0 || i >= length) ? '0' : d[i];
    }
    if (scientific) strfmt(dst, 8, "e%d", exponent);
    else *dst = 0;
}

bool calculate(const char *expression, char *result, int cap) {
    if (!result || cap <= 0) return false;
    Reader r = {expression ? expression : "", NULL};
    Number value = sum(&r, 0);
    if (peek(&r)) fail(&r, "Invalid expression");
    char answer[40];
    if (!r.error) {
        format_number(answer, value);
        if ((int)strlen(answer) >= cap) fail(&r, "Result too long");
    }
    copystr(result, r.error ? r.error : answer, cap);
    return !r.error;
}

/* Editing keeps the source intact. Only an explicit '=' records a calculation. */
enum { CAP = 128, RECENT = 6 };
typedef struct { char expression[CAP], result[40]; } Entry;
static Entry history[RECENT];
static int count;
static char expr[CAP], value[40] = "0";
static bool valid = true, settled, browsing;
static int pressed;
static u32 release_at;

static const char keys[] = "C@%/789*456-123+~0.=";
enum { BACK = 8, COPY = 256, HISTORY, ERASE, RECALL };

static bool operand_end(char c) {
    return digit(c) || c == '.' || c == ')' || c == '%';
}

static int open_groups(const char *s) {
    int balance = 0;
    for (; *s; s++) balance += (*s == '(') - (*s == ')');
    return balance;
}

static bool close_groups(char *s, int capacity) {
    int n = strlen(s), missing = open_groups(s);
    if (n + missing >= capacity) return false;
    while (missing-- > 0) s[n++] = ')';
    s[n] = 0;
    return true;
}

static void preview(void) {
    char candidate[CAP*2];
    strcpy(candidate, expr);
    int n = strlen(candidate);
    while (n && (op(candidate[n-1]) || candidate[n-1] == '(')) candidate[--n] = 0;
    close_groups(candidate, sizeof(candidate));
    valid = calculate(n ? candidate : "0", value, sizeof(value));
}

static void commit(void) {
    if (settled || !*expr) return;
    int n = strlen(expr);
    if (operand_end(expr[n-1]) && !close_groups(expr, CAP)) {
        toast("Expression too long");
        return;
    }
    valid = calculate(expr, value, sizeof(value));
    settled = true;
    if (!valid) return;
    if (count && !strcmp(history[0].expression, expr)) return;
    count = min(count+1, RECENT);
    memmove(history+1, history, (count-1)*sizeof(Entry));
    strcpy(history[0].expression, expr);
    strcpy(history[0].result, value);
}

static void paste(void) {
    const char *s = clipboard_get();
    char tmp[40];
    if (!s || !*s) { toast("Clipboard is empty"); return; }
    if (!calculate(s, tmp, sizeof(tmp))) { toast("Copy a number or expression"); return; }
    char compact[CAP];
    int n = 0;
    for (; *s; ++s) if (!space(*s)) {
        if (n >= CAP-1) { toast("Expression too long"); return; }
        compact[n++] = *s;
    }
    compact[n] = 0;
    strcpy(expr, compact);
    settled = browsing = false;
    preview();
}

static void change_sign(int n) {
    int pos = n;
    while (pos && expr[pos-1] == '%') pos--;
    if (pos && expr[pos-1] == ')') {
        int depth = 0;
        do {
            char c = expr[--pos];
            depth += (c == ')') - (c == '(');
        } while (pos && depth > 0);
    } else {
        while (pos) {
            char c = expr[pos-1];
            if (digit(c) || c == '.' || c == 'e' || c == 'E') pos--;
            else if (pos > 1 && (c == '-' || c == '+') &&
                     (expr[pos-2] == 'e' || expr[pos-2] == 'E')) pos--;
            else break;
        }
    }
    if (pos && expr[pos-1] == '-' &&
        (pos == 1 || op(expr[pos-2]) || expr[pos-2] == '(')) {
        memmove(expr+pos-1, expr+pos, n-pos+1);
    } else {
        memmove(expr+pos+1, expr+pos, n-pos+1);
        expr[pos] = '-';
    }
}

static void edit(int c) {
    if (c == 'C') {
        expr[0] = 0;
        settled = false;
        preview();
        return;
    }
    if (c == BACK) {
        int n = strlen(expr);
        if (n) expr[n-1] = 0;
        settled = false;
        preview();
        return;
    }
    if (settled) {
        if (valid && (op(c) || c == '~' || c == '%')) strcpy(expr, value);
        else expr[0] = 0;
        settled = false;
        preview();
    }
    int n = strlen(expr);
    if (n > CAP-4) { toast("Expression too long"); return; }
    char last = n ? expr[n-1] : 0;
    if (c == '@') c = (open_groups(expr) && operand_end(last)) ? ')' : '(';
    if (c == '~') change_sign(n);
    else {
        if (c == ')' && (!open_groups(expr) || !operand_end(last))) return;
        if (c == '%' && !operand_end(last)) return;
        if ((c == '(' && operand_end(last)) ||
            ((digit(c) || c == '.') && (last == ')' || last == '%'))) expr[n++] = '*';
        if (c == '.') {
            int start = n;
            while (start && digit(expr[start-1])) start--;
            if (start && (expr[start-1] == '.' || expr[start-1] == 'e' || expr[start-1] == 'E')) return;
            if (start == n) expr[n++] = '0';
        }
        if (op(c) && c != '-') {
            while (n && op(expr[n-1])) n--;
            if (!n || expr[n-1] == '(') return;
        }
        expr[n++] = c;
        expr[n] = 0;
    }
    preview();
}

static void activate(int c) {
    if (c == HISTORY) { browsing = !browsing; return; }
    if (c == ERASE) { count = 0; return; }
    if (c >= RECALL && c < RECALL+count) {
        strcpy(expr, history[c-RECALL].expression);
        strcpy(value, history[c-RECALL].result);
        browsing = false;
        settled = valid = true;
        return;
    }
    if (c == COPY) {
        if (!valid) { toast("No result to copy"); return; }
        clipboard_set(value, strlen(value));
        toast("Result copied");
    } else {
        browsing = false;
        if (c == '=') commit();
        else edit(c);
    }
    pressed = (c == '(' || c == ')') ? '@' : c;
    release_at = millis()+105;
}

/* Geometry shared by rendering and hit testing. */
typedef struct {
    int x, y, width, height, pitch_x, pitch_y;
    int side, side_w, row;
    bool wide;
} Layout;

static Layout layout(int w, int h) {
    Layout a;
    a.wide = w >= 688;
    int extra = clamp(min((w-(a.wide ? 688 : 336))/4, (h-430)/5), 0, 16);
    a.pitch_x = 76 + extra;
    a.pitch_y = 60 + extra + min(0, (h-434)/5);
    a.width = 4*a.pitch_x + 32;
    a.height = 5*a.pitch_y + 130;
    a.x = (w-a.width-(a.wide ? 352 : 0))/2;
    a.y = (h-a.height)/2;
    a.side = a.wide ? a.x + a.width + 16 : a.x;
    a.side_w = a.wide ? 336 : a.width;
    a.row = (a.height - 64) / RECENT;
    return a;
}

static int hit(Layout a, int x, int y) {
    if (browsing || a.wide) {
        int left = a.side+16, top = a.y+8, span = a.side_w-32;
        if (!a.wide && inside(x,y,left,top,108,36)) return HISTORY;
        if (count && inside(x,y,left+span-62,top,62,36)) return ERASE;
        for (int i = 0; i < count; i++)
            if (inside(x,y,left,a.y+52+i*a.row,span,a.row-2)) return RECALL+i;
        if (!a.wide) return 0;
    }
    if (!a.wide && inside(x,y,a.x+16,a.y+8,36,36)) return HISTORY;
    if (inside(x,y,a.x+(a.wide ? 16 : 54),a.y+8,36,36)) return COPY;
    if (inside(x,y,a.x+16,a.y+54,40,40)) return BACK;
    for (int i = 0; i < 20; ++i)
        if (inside(x,y,a.x+20+(i%4)*a.pitch_x,a.y+118+(i/4)*a.pitch_y,
                   a.pitch_x-8,a.pitch_y-8)) return keys[i];
    return 0;
}

static void glyph(int c, int x, int y, u32 ink) {
    switch (c) {
    case '*':
        line(x-6,y-6,x+6,y+6,2,ink);
        line(x+6,y-6,x-6,y+6,2,ink);
        break;
    case '/':
        line(x-8,y,x+8,y,2,ink);
        disc(x,y-7,2,ink);
        disc(x,y+7,2,ink);
        break;
    case '+':
    case '-':
        line(x-8,y,x+8,y,2,ink);
        if (c == '+') line(x,y-8,x,y+8,2,ink);
        break;
    case '=':
        line(x-8,y-4,x+8,y-4,2,ink);
        line(x-8,y+4,x+8,y+4,2,ink);
        break;
    case '~':
        line(x-6,y-4,x+6,y-4,2,ink);
        line(x,y-10,x,y+2,2,ink);
        line(x-6,y+7,x+6,y+7,2,ink);
        break;
    case '%':
        ring(x-5,y-5,4,2,ink);
        ring(x+5,y+5,4,2,ink);
        line(x-7,y+8,x+7,y-8,2,ink);
        break;
    case '.': disc(x,y+6,2,ink); break;
    case 'C': text_center(x,y-9,"AC",18,BOLD,ink); break;
    case '@': text_center(x,y-11,"( )",22,REG,ink); break;
    case BACK:
        line(x-11,y,x-5,y-8,2,ink);
        line(x-11,y,x-5,y+8,2,ink);
        line(x-5,y-8,x+11,y-8,2,ink);
        line(x-5,y+8,x+11,y+8,2,ink);
        line(x+11,y-8,x+11,y+8,2,ink);
        line(x,y-3,x+6,y+3,2,ink);
        line(x,y+3,x+6,y-3,2,ink);
        break;
    case COPY:
        outline(x-4,y-4,12,14,3,ink);
        outline(x-3,y-3,10,12,2,ink);
        line(x-8,y+4,x-8,y-8,2,ink);
        line(x-8,y-8,x+2,y-8,2,ink);
        break;
    case HISTORY:
        ring(x,y,9,2,ink);
        line(x,y-4,x,y,2,ink);
        line(x,y,x+4,y+2,2,ink);
        break;
    default: {
        char label[] = {(char)c,0};
        text_center(x,y-12,label,24,BOLD,ink);
    }
    }
}

static void draw_key(int c, int x, int y, int w, int h) {
    bool hot = hover(x,y,w,h), down = pressed == c;
    u32 bg = WHITE, ink = INK;
    if (c == 'C') { bg = 0xFFE4DE; ink = 0xAE3A31; }
    if (c == '@' || c == '%') { bg = 0xE4EAF5; ink = 0x354867; }
    if (op(c)) { bg = 0xD9E6FF; ink = 0x2156C7; }
    if (c == '=') { bg = BLUE; ink = WHITE; }
    u32 tint = c == '=' ? 0x10298F : c == 'C' ? CORAL : BLUE;
    if (down || hot) bg = mix(bg,tint,down ? 56 : 24);
    if (down) y++;
    roundrect(x,y+1,w,h,9,c == '=' ? 0x244CB2 : 0xCDD8E9);
    if (c == '=') roundgrad(x,y,w,h,9,mix(bg,SKY,34),bg);
    else roundrect(x,y,w,h,9,bg);
    glyph(c,x+w/2,y+h/2,ink);
}

static void tool(int c, int x, int y, int size) {
    bool hot = hover(x,y,size,size), down = pressed == c;
    if (hot || down) roundrect(x,y,size,size,8,down ? 0xC6D9FF : 0xE0E9FB);
    glyph(c,x+size/2,y+size/2,hot || down ? BLUE : SUB);
}

/* Walk back from the right edge so the newest input is always in view. */
static void formula(int left, int right, int cy, const char *s, bool equals) {
    clip_push(left,cy-13,right-left,26);
    if (equals) {
        text_right(right,cy-8,"=",16,REG,SUB);
        right -= 18;
    }
    for (int i = (int)strlen(s)-1; i >= 0 && right > left; i--) {
        char c = s[i];
        if (op(c) && i && operand_end(s[i-1])) {
            int x = right-11;
            if (c == '*') {
                line(x-3,cy-3,x+3,cy+3,2,SUB);
                line(x+3,cy-3,x-3,cy+3,2,SUB);
            } else {
                line(x-4,cy,x+4,cy,2,SUB);
                if (c == '+') line(x,cy-4,x,cy+4,2,SUB);
                if (c == '/') { disc(x,cy-4,1,SUB); disc(x,cy+4,1,SUB); }
            }
            right -= 22;
        } else {
            char ch[] = {c, 0};
            right -= measure(ch,16,REG);
            text(right,cy-8,ch,16,REG,SUB);
        }
    }
    clip_pop();
}

static int fitting_size(const char *s, int width, int maximum) {
    static const int sizes[] = {48,40,36,32,28,26,24,22,20,18,16,14};
    for (int i = 0; i < ARRAY_LEN(sizes); i++) {
        int size = sizes[i];
        if (size <= maximum && measure(s,size,BOLD) <= width) return size;
    }
    return 14;
}

static void readout(Layout a) {
    int left = a.x+66, right = a.x+a.width-20, mid = a.y+74;
    if (!a.wide) tool(HISTORY,a.x+16,a.y+8,36);
    tool(COPY,a.x+(a.wide ? 16 : 54),a.y+8,36);
    tool(BACK,a.x+16,a.y+54,40);
    const char *shown = value;
    if (!settled && valid && *expr) {
        /* A lone operand stays exactly as typed, including a trailing point. */
        const char *p = expr + (expr[0] == '-');
        while (digit(*p) || *p == '.') p++;
        if (!*p && measure(expr,14,BOLD) <= right-left)
            shown = expr[0] == '-' && !expr[1] ? "-0" : expr;
    }
    if (shown == value && *expr)
        formula(a.x+(a.wide ? 64 : 98),right,a.y+26,expr,valid && settled);
    int size = fitting_size(shown,right-left,valid ? 48 : 20);
    clip_push(left,mid-32,right-left+2,64);
    text_right(right,mid-size/2,shown,size,BOLD,valid ? INK : 0xB13B33);
    clip_pop();
}

static void recent(Layout a) {
    int left = a.side+16, top = a.y+8, span = a.side_w-32;
    if (a.wide) rect(a.side-8,a.y+12,1,a.height-32,0xD1DDEC);
    else {
        u32 ink = hover(left,top,108,36) ? BLUE : SUB;
        line(left+6,top+18,left+21,top+18,2,ink);
        line(left+6,top+18,left+12,top+12,2,ink);
        line(left+6,top+18,left+12,top+24,2,ink);
    }
    text(left+(a.wide ? 8 : 32),top+8,"History",20,BOLD,INK);
    if (!count) {
        int cx = left+span/2, cy = a.y+a.height/2;
        glyph(HISTORY,cx,cy-28,SUB);
        text_center(cx,cy,"No recent results",16,BOLD,INK);
        text_center(cx,cy+26,"Press = to save a calculation",14,REG,SUB);
        return;
    }
    int clear_x = left+span-62;
    if (hover(clear_x,top,62,36)) roundrect(clear_x,top,62,36,8,0xDEE9FD);
    text_center(clear_x+31,top+11,"Clear",14,BOLD,BLUE);
    for (int i = 0; i < count; i++) {
        int y = a.y+52+i*a.row;
        bool hot = hover(left,y,span,a.row-2);
        if (hot) roundrect(left,y,span,a.row-2,8,0xE1EAFC);
        int right = left+span-10, center = y+(a.row-2)/2;
        formula(left+10,right,center-12,history[i].expression,true);
        int size = fitting_size(history[i].result,span-20,20);
        text_right(right,center+10-size/2,history[i].result,size,BOLD,hot ? BLUE : INK);
        if (i+1 < count) rect(left+10,y+a.row-1,span-20,1,RULE);
    }
}

void calc_draw(int w, int h) {
    Layout a = layout(w,h);
    gradient(0,0,w,h,PAPER,0xEBF0F9);
    if (a.wide || browsing) recent(a);
    if (browsing && !a.wide) return;
    readout(a);
    for (int i = 0; i < 20; i++)
        draw_key(keys[i],a.x+20+(i%4)*a.pitch_x,a.y+118+(i/4)*a.pitch_y,
                 a.pitch_x-8,a.pitch_y-8);
}

void calc_event(const Input *e, int w, int h) {
    if (e->type == APP_BLUR || e->type == APP_RESIZE) {
        pressed = 0;
        if (e->type == APP_RESIZE) browsing = false;
    } else if (e->type == APP_DOWN && e->button == 1) {
        int c = hit(layout(w,h),e->x,e->y);
        if (c) activate(c);
    } else if (e->type == EV_KEY) {
        int c = e->ch;
        if (e->mods & MOD_CTRL) {
            if (c == 'c' || c == 'C') activate(COPY);
            if (c == 'v' || c == 'V') paste();
            if ((c == 'h' || c == 'H') && !layout(w,h).wide) activate(HISTORY);
            return;
        }
        if (browsing && (e->key == KEY_ESC || e->key == KEY_BACKSPACE)) {
            browsing = false;
            return;
        }
        if (e->key == KEY_ENTER || e->key == 0x9c || c == '=') activate('=');
        else if (e->key == KEY_BACKSPACE) activate(BACK);
        else if (e->key == KEY_ESC || e->key == KEY_DELETE || c == 'c' || c == 'C') activate('C');
        else if (e->key == KEY_F9) activate('~');
        else if (c == 'x' || c == 'X') activate('*');
        else if (digit(c) || op(c) || c == '(' || c == ')' || c == '.' || c == '%') activate(c);
    }
}

void calc_tick(u32 now, bool active) {
    (void)active;
    if (pressed && (i32)(now-release_at) >= 0) {
        pressed = 0;
        redraw();
    }
}
