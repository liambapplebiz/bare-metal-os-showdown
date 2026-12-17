#include "ui.h"
#include "fs.h"

/* Document offsets are byte positions between ASCII characters. A CRLF pair
   is a single step for navigation and deletion, but stays intact on disk. */
enum { LIMIT = 65535, MAX_SPAN = 760, BAR = 54, FOOT = 34, LEADING = 24, FONT = 16 };
enum { EDIT, NAME, SWITCH };
enum { NO_DRAG, SELECT, SCROLL, FIELD };
enum { STAY = -2, NEW = -1 };

typedef struct { int mark, pos; } Range;
static int low(Range r) { return min(r.mark, r.pos); }
static int high(Range r) { return max(r.mark, r.pos); }
static bool selected(Range r) { return r.mark != r.pos; }
static Range point(int p) { return (Range){p, p}; }

static char doc[LIMIT + 1], saved[LIMIT + 1], filename[FS_NAME + 1];
static int length, saved_len;
static bool dirty, opened, focused, caret, at_wrap, crlf, changed_elsewhere;
static Range sel;
static u32 blink_at, click_at, drag_at;
static int drag, drag_x, drag_y, grab, click_x, click_y;
static int width, height, margin, span, visible, top, first, goal;
static int advance[128], words, lines, rows;
static u16 starts[LIMIT + 1];
static int dialog, pending = STAY, choice;
static char field[FS_NAME + 1], pending_name[FS_NAME + 1], warning[96];
static u32 pending_generation;
static bool same_copy(int slot);
static Range name_sel;

/* Keep both sides of a replacement. The byte pool always fits a complete
   Select All + Paste, even when both documents are full. */
typedef struct {
    Range before;
    int start, offset, removed, added;
} Edit;
static Edit history[256];
static char pool[2 * LIMIT];
static int applied, total;
static bool typing;
static u32 typed_at;

bool notes_dirty(void) { return dirty; }

static void wake(void) {
    blink_at = millis();
    caret = true;
}

static bool newline(char c) { return c == '\r' || c == '\n'; }
static bool space(char c) { return c == ' ' || c == '\t'; }
static bool plain(const char *s, int n) {
    for (int i = 0; i < n; i++)
        if ((s[i] < 32 || s[i] > 126) && s[i] != '\t' && !newline(s[i])) return false;
    return true;
}
static int kind(char c) {
    if (newline(c)) return 0;
    if (space(c)) return 1;
    if (c == '_' || (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') ||
        (c >= '0' && c <= '9')) return 2;
    return 3;
}
static int prev(int p) {
    if (!p) return 0;
    return p - (p >= 2 && doc[p - 2] == '\r' && doc[p - 1] == '\n' ? 2 : 1);
}
static int next(int p) {
    if (p >= length) return length;
    return p + (doc[p] == '\r' && doc[p + 1] == '\n' ? 2 : 1);
}
static int across(int p, bool right, bool word) {
    if (!word) return right ? next(p) : prev(p);
    if (right) {
        int k = kind(doc[p]);
        while (p < length && kind(doc[p]) == k) p = next(p);
        while (p < length && kind(doc[p]) <= 1) p = next(p);
    } else {
        while (p && kind(doc[p - 1]) <= 1) p = prev(p);
        if (p) {
            int k = kind(doc[p - 1]);
            while (p && kind(doc[p - 1]) == k) p = prev(p);
        }
    }
    return p;
}

/* Hard breaks contribute to the line count. Soft wraps only affect display.
   starts[] has one entry per visible row, including a final empty row. */
static void reflow(void) {
    words = 0;
    rows = lines = 1;
    bool in_word = false;
    for (int p = 0; p < length;) {
        int x = 0, last_space = -1, start = p;
        while (p < length && !newline(doc[p])) {
            int dx = advance[(u8)doc[p]];
            if (x + dx > span && p > start) {
                if (last_space > start) p = last_space;
                break;
            }
            x += dx;
            if (space(doc[p])) last_space = p + 1;
            p++;
        }
        for (int i = start; i < p; i++) {
            bool now = !space(doc[i]);
            if (now && !in_word) words++;
            in_word = now;
        }
        if (p == length) break;
        if (newline(doc[p])) { lines++; in_word = false; p = next(p); }
        starts[rows++] = p;
    }
    first = clamp(first, 0, max(0, rows - visible));
}

static int end_of(int r) {
    if (r + 1 == rows) return length;
    int p = starts[r + 1];
    return newline(doc[p - 1]) ? prev(p) : p;
}
static int row_of(int p) {
    int lo = 0, hi = rows;
    while (hi - lo > 1) {
        int mid = (hi + lo) / 2;
        if (starts[mid] > p) hi = mid;
        else lo = mid;
    }
    return lo;
}
static int current_row(void) {
    int r = row_of(sel.pos);
    if (at_wrap && r && starts[r] == sel.pos && end_of(r - 1) == sel.pos) r--;
    return r;
}
static void reveal(void) {
    int r = current_row();
    first = clamp(first, max(0, r - visible + 1), min(r, max(0, rows - visible)));
}
static int column(int r, int p) {
    int x = 0;
    for (int i = starts[r]; i < p; i++) x += advance[(u8)doc[i]];
    return x;
}
static int hit(int r, int x) {
    int end = end_of(r);
    for (int i = starts[r]; i < end; i++) {
        int dx = advance[(u8)doc[i]];
        if (x * 2 < dx) return i;
        x -= dx;
    }
    return end;
}
static void resize(int w, int h) {
    width = w;
    height = h;
    span = min(MAX_SPAN, max(80, w - 48));
    margin = (w - span) / 2;
    visible = max(1, (h - BAR - FOOT - 24) / LEADING);
    top = BAR + (h - BAR - FOOT - visible * LEADING) / 2;
    if (!advance[32]) {
        char ch[2] = {0};
        for (int i = 32; i < 127; i++) {
            ch[0] = i;
            advance[i] = max(1, measure(ch, FONT, REG));
        }
        advance['\t'] = 4 * advance[32];
    }
    at_wrap = false;
    goal = -1;
    reflow();
    reveal();
}

static void splice(int p, int cut, const char *s, int n, Range after) {
    memmove(doc + p + n, doc + p + cut, length - p - cut + 1);
    if (n) memcpy(doc + p, s, n);
    length += n - cut;
    sel = after;
    if (sel.pos && doc[sel.pos - 1] == '\r' && doc[sel.pos] == '\n')
        sel = point(sel.pos + 1);
    dirty = length != saved_len || memcmp(doc, saved, length) != 0;
    goal = -1;
    at_wrap = false;
    reflow();
    reveal();
}
static void edit(Range range, const char *s, int n, bool group) {
    int p = low(range), cut = high(range) - p;
    if (!cut && !n) return;
    if (length - cut + n > LIMIT) { toast("Notes holds up to 65,535 characters."); return; }
    if (!plain(s, n)) { toast("Only plain ASCII text can be pasted."); return; }

    total = applied;
    Edit *last = total ? &history[total - 1] : NULL;
    int used = last ? last->offset + last->removed + last->added : 0;
    u32 now = millis();
    bool join = typing && group && !cut && last && now - typed_at < 1250 &&
                last->added < 64 && p == last->start + last->added &&
                used < ARRAY_LEN(pool);
    if (join) {
        last->added++;
        pool[used] = *s;
    } else {
        int drop = 0, freed = 0;
        while (total - drop >= ARRAY_LEN(history) || used - freed + n + cut > ARRAY_LEN(pool)) {
            Edit *oldest = &history[drop++];
            freed += oldest->removed + oldest->added;
        }
        if (drop) {
            total -= drop;
            used -= freed;
            memmove(pool, pool + freed, used);
            memmove(history, history + drop, total * sizeof(Edit));
            for (int i = 0; i < total; i++) history[i].offset -= freed;
        }
        history[total++] = (Edit){sel, p, used, cut, n};
        memcpy(pool + used, doc + p, cut);
        if (n) memcpy(pool + used + cut, s, n);
    }
    applied = total;
    typed_at = now;
    typing = group && !space(*s);
    splice(p, cut, s, n, point(p + n));
}
static void undo(bool redo) {
    typing = false;
    if (redo ? applied == total : !applied) return;
    Edit e = history[redo ? applied++ : --applied];
    int p = e.start;
    if (redo) splice(p, e.removed, pool + e.offset + e.removed, e.added, point(p + e.added));
    else splice(p, e.added, pool + e.offset, e.removed, e.before);
}

static bool readable(int slot) {
    if (slot == NEW) return true;
    if (!fs_name(slot)) { toast("File no longer available."); return false; }
    if (fs_size(slot) > LIMIT) { toast("File exceeds the 65,535 character limit."); return false; }
    if (!plain((const char *)fs_data(slot), fs_size(slot))) {
        toast("Notes opens plain ASCII text files.");
        return false;
    }
    return true;
}
static void dismiss(void) {
    dialog = EDIT;
    pending = STAY;
    drag = NO_DRAG;
    typing = false;
    wake();
}
static void snapshot(void) {
    saved_len = length;
    memcpy(saved, doc, length + 1);
    dirty = changed_elsewhere = false;
}
static void load(int slot) {
    /* An open request may have been waiting in the dialog while Files
       reused its slot. Validate the target before discarding the draft. */
    bool replaced = slot >= 0 && slot == pending &&
                    (fs_find(pending_name) != slot || fs_generation(slot) != pending_generation);
    dismiss();
    if (replaced) { toast("The requested file changed. Please reopen it."); return; }
    if (!readable(slot)) return;
    filename[0] = doc[0] = 0;
    length = 0;
    crlf = false;
    if (slot >= 0) {
        strcpy(filename, fs_name(slot));
        length = fs_size(slot);
        memcpy(doc, fs_data(slot), length + 1);
        for (int i = 0; i < length; i++)
            if (newline(doc[i])) { crlf = doc[i] == '\r' && doc[i + 1] == '\n'; break; }
    }
    snapshot();
    first = applied = total = 0;
    sel = point(0);
    click_at = 0;
    at_wrap = false;
    goal = -1;
    reflow();
}
void notes_open(int slot) {
    if (!width) resize(570, 446);
    if (!readable(slot)) return;
    opened = true;
    if (!dirty) { dismiss(); load(slot); }
    else if (slot == NEW || !same_copy(slot)) {
        drag = NO_DRAG;
        typing = false;
        dialog = SWITCH;
        pending = slot;
        pending_generation = fs_generation(slot);
        if (slot >= 0) strcpy(pending_name, fs_name(slot));
        choice = 0;
        wake();
    } else dismiss();
    redraw();
}

static void save_as(const char *reason) {
    dialog = NAME;
    choice = 0;
    drag = NO_DRAG;
    typing = false;
    copystr(warning, reason, sizeof(warning));
    if (*filename) strcpy(field, filename);
    else {
        strcpy(field, "Untitled.txt");
        for (int i = 2; fs_find(field) >= 0; i++)
            strfmt(field, sizeof(field), "Untitled %d.txt", i);
    }
    name_sel = (Range){0, strlen(field)};
    wake();
}
static bool same_copy(int slot) {
    return slot >= 0 && slot == fs_find(filename) && (int)fs_size(slot) == saved_len &&
           !memcmp(saved, fs_data(slot), saved_len);
}
static void save(void) {
    typing = false;
    bool naming = dialog == NAME;
    if (!naming && !*filename) { save_as(""); return; }
    const char *name = naming ? field : filename;
    int slot = fs_find(name);
    if (name[0] == '.') {
        strcpy(warning, "Names starting with a dot are reserved.");
        return;
    }
    if (naming && (!*name || name[0] == ' ' || name[strlen(name) - 1] == ' ')) {
        strcpy(warning, "Enter a name without spaces at either end.");
        return;
    }
    /* Another app may have edited, moved or deleted our file since opening.
       Never replace an unrelated file or silently undo an external edit. */
    if (!same_copy(slot)) {
        if (!naming) { save_as("The original changed. Choose a new name."); return; }
        if (slot >= 0) { strcpy(warning, "Name already in use. Choose a different name."); return; }
    }
    if (!fs_write(name, doc, length)) {
        if (naming) copystr(warning, fs_error(), sizeof(warning));
        else toast(fs_error());
        return;
    }
    strcpy(filename, fs_name(fs_find(name)));
    snapshot();
    if (pending != STAY) load(pending);
    else dismiss();
    toast(fs_persistent() ? "File saved" : "Saved in memory only");
}

/* The filename field accepts the same printable characters as the volume. */
static void name_edit(const char *s, int n) {
    int a = low(name_sel), b = high(name_sel), len = strlen(field);
    if (len - (b - a) + n > FS_NAME) {
        strcpy(warning, "Use at most 31 characters.");
        return;
    }
    for (int i = 0; i < n; i++)
        if (s[i] < 32 || s[i] > 126) { strcpy(warning, "Use a single line of text."); return; }
    memmove(field + a + n, field + b, len - b + 1);
    if (n) memcpy(field + a, s, n);
    name_sel = point(a + n);
    warning[0] = 0;
}
static void name_key(int k, int c, bool ctrl, bool shift) {
    int p = name_sel.pos, n = strlen(field);
    if (ctrl && c == 'a') { name_sel = (Range){0, n}; return; }
    if (ctrl && (c == 'c' || c == 'x')) {
        if (selected(name_sel)) {
            clipboard_set(field + low(name_sel), high(name_sel) - low(name_sel));
            if (c == 'x') name_edit("", 0);
        }
        return;
    }
    if (ctrl && c == 'v') {
        const char *s = clipboard_get();
        if (s && *s) name_edit(s, strlen(s));
        return;
    }
    if (k == KEY_HOME || (ctrl && k == KEY_LEFT)) p = 0;
    else if (k == KEY_END || (ctrl && k == KEY_RIGHT)) p = n;
    else if (k == KEY_LEFT) p = !shift && selected(name_sel) ? low(name_sel) : max(0, p - 1);
    else if (k == KEY_RIGHT) p = !shift && selected(name_sel) ? high(name_sel) : min(n, p + 1);
    else if (k == KEY_BACKSPACE || k == KEY_DELETE) {
        if (!selected(name_sel))
            name_sel.mark = k == KEY_DELETE ? min(n, p + 1) : max(0, p - 1);
        name_edit("", 0);
        return;
    } else {
        if (!ctrl && c >= 32 && c <= 126) {
            char ch = c;
            name_edit(&ch, 1);
        }
        return;
    }
    name_sel.pos = p;
    if (!shift) name_sel.mark = p;
}

static void keypress(int k, int c, bool ctrl, bool shift) {
    click_at = 0;
    if (ctrl && c >= 'A' && c <= 'Z') c += 'a' - 'A';
    if (dialog) {
        if (k == KEY_ESC) dismiss();
        else if (k == KEY_ENTER || k == 0x9c || (dialog == SWITCH && k == KEY_SPACE)) {
            if (choice == 1) dismiss();
            else if (choice == 2) load(pending);
            else save();
        } else if (k == KEY_TAB || (dialog == SWITCH && (k == KEY_LEFT || k == KEY_RIGHT))) {
            int count = dialog == SWITCH ? 3 : 2;
            choice = (choice + ((k == KEY_RIGHT || (k == KEY_TAB && shift)) ? count - 1 : 1)) % count;
        } else if (dialog == NAME) { choice = 0; name_key(k, c, ctrl, shift); }
        return;
    }
    if (!ctrl && c >= 32 && c <= 126) {
        char ch = c;
        edit(sel, &ch, 1, true);
        return;
    }
    typing = false;
    if (k == KEY_F2 || (ctrl && c == 's' && shift)) { save_as(""); return; }
    if (ctrl && c == 's') { save(); return; }
    if (ctrl && c == 'n') { notes_open(NEW); return; }
    if (ctrl && (c == 'z' || c == 'y')) { undo(shift || c == 'y'); return; }
    if (ctrl && c == 'a') {
        sel = (Range){0, length};
        at_wrap = false;
        goal = -1;
        reveal();
        return;
    }
    if (ctrl && (c == 'c' || c == 'x')) {
        if (selected(sel)) {
            clipboard_set(doc + low(sel), high(sel) - low(sel));
            if (c == 'x') edit(sel, "", 0, false);
        }
        return;
    }
    if ((ctrl && c == 'v') || (shift && k == KEY_INSERT)) {
        const char *s = clipboard_get();
        if (s && *s) edit(sel, s, strlen(s), false);
        return;
    }
    if (k == KEY_ENTER || k == 0x9c) {
        edit(sel, crlf ? "\r\n" : "\n", crlf ? 2 : 1, false);
        return;
    }
    if (k == KEY_TAB) { edit(sel, "\t", 1, false); return; }
    if (k == KEY_BACKSPACE || k == KEY_DELETE) {
        Range rm = sel;
        if (!selected(rm)) rm.mark = across(rm.pos, k == KEY_DELETE, ctrl);
        edit(rm, "", 0, false);
        return;
    }

    int p = sel.pos, r = current_row();
    bool wrap = false;
    if (k == KEY_UP || k == KEY_DOWN || k == KEY_PGUP || k == KEY_PGDN) {
        if (goal == -1) goal = column(r, p);
        int step = k == KEY_PGUP || k == KEY_PGDN ? max(1, visible - 1) : 1;
        if (k == KEY_UP || k == KEY_PGUP) step = -step;
        if (abs(step) > 1) first = clamp(first + step, 0, max(0, rows - visible));
        int to = clamp(r + step, 0, rows - 1);
        p = to == r ? (step < 0 ? 0 : length) : hit(to, goal);
        wrap = p == end_of(to);
    } else {
        goal = -1;
        if (k == KEY_HOME) p = ctrl ? 0 : starts[r];
        else if (k == KEY_END) { p = ctrl ? length : end_of(r); wrap = true; }
        else if (k == KEY_LEFT || k == KEY_RIGHT) {
            bool right = k == KEY_RIGHT;
            if (!shift && selected(sel)) p = right ? high(sel) : low(sel);
            else p = across(p, right, ctrl);
        } else if (k == KEY_ESC) shift = false;
        else return;
    }
    sel.pos = p;
    if (!shift) sel.mark = p;
    at_wrap = wrap;
    reveal();
}

enum { TOOL_Y = (BAR - 32) / 2, POP_W = 452 };
static int pop_left(void) { return (width - POP_W) / 2; }
static int pop_height(void) { return dialog == SWITCH ? 156 : 198; }
static int pop_top(void) { return (height - pop_height()) / 2; }
static int track(void) { return height - BAR - FOOT - 24; }
static int thumb(void) { return min(track() - 1, max(28, track() * visible / rows)); }
static int thumb_top(void) { return BAR + 12 + (track() - thumb()) * first / (rows - visible); }

/* The toolbar keeps its editing actions in place as filenames change. */
static int display_name(char *label) {
    strcpy(label, *filename ? filename : "Untitled");
    int limit = width - 352;
    if (measure(label, 15, BOLD) > limit) {
        int n = strlen(label);
        do { strcpy(label + --n, "..."); }
        while (n && measure(label, 15, BOLD) > limit);
    }
    return measure(label, 15, BOLD) + 60;
}
static void history_button(int x, bool redo) {
    bool enabled = redo ? applied < total : applied > 0;
    bool hot = enabled && !dialog && hover(x, TOOL_Y, 32, 32);
    if (hot) roundrect(x, TOOL_Y, 32, 32, 8, 0xe6edfb);
    u32 c = !enabled ? 0xb7c2d3 : hot ? BLUE : INK;
    int d = redo ? -1 : 1, y = BAR / 2;
    x += 16;
    line(x - 7*d, y - 3, x - 3*d, y - 7, 2, c);
    line(x - 7*d, y - 3, x - 3*d, y + 1, 2, c);
    line(x - 7*d, y - 3, x + 3*d, y - 3, 2, c);
    line(x + 3*d, y - 3, x + 6*d, y, 2, c);
    line(x + 6*d, y, x + 6*d, y + 3, 2, c);
    line(x + 6*d, y + 3, x + 3*d, y + 6, 2, c);
    line(x + 3*d, y + 6, x - 3*d, y + 6, 2, c);
}
static void toolbar(int w) {
    rect(0, 0, w, BAR, PAPER);
    rect(0, BAR - 1, w, 1, RULE);
    char title[FS_NAME + 4];
    int size = display_name(title), y = BAR / 2;
    bool hot = !dialog && hover(12, TOOL_Y, size, 32);
    if (hot) roundrect(12, TOOL_Y, size, 32, 8, 0xe6edfb);
    /* Ruled page and pencil. */
    roundrect(21, y - 9, 15, 18, 3, BLUE);
    rect(24, y - 4, 9, 1, WHITE);
    rect(24, y, 9, 1, WHITE);
    rect(24, y + 4, 6, 1, WHITE);
    text(46, (BAR - 15) / 2, title, 15, BOLD, hot ? BLUE : INK);
    int x = size - 3;
    u32 c = hot ? BLUE : SUB;
    line(x - 4, y + 3, x + 2, y - 3, 3, c);
    line(x + 4, y - 5, x + 5, y - 4, 2, c);
    triangle(x - 6, y + 6, x - 5, y + 2, x - 2, y + 5, c);

    history_button(w - 266, false);
    history_button(w - 230, true);
    rect(w - 190, y - 10, 1, 20, RULE);
    x = w - 178;
    hot = !dialog && hover(x, TOOL_Y, 72, 32);
    roundrect(x, TOOL_Y, 72, 32, 8, hot ? 0xe6edfb : WHITE);
    outline(x, TOOL_Y, 72, 32, 8, hot ? 0xc1d2ed : RULE);
    rect(x + 12, y - 1, 12, 2, INK);
    rect(x + 17, y - 6, 2, 12, INK);
    text_center(x + 46, y - 7, "New", 14, BOLD, INK);
    x = w - 96;
    hot = !dialog && hover(x, TOOL_Y, 76, 32);
    roundrect(x, TOOL_Y, 76, 32, 8, hot ? 0x255ad1 : BLUE);
    line(x + 18, y - 7, x + 18, y + 1, 2, WHITE);
    line(x + 14, y - 2, x + 18, y + 2, 2, WHITE);
    line(x + 22, y - 2, x + 18, y + 2, 2, WHITE);
    roundrect(x + 11, y + 5, 15, 2, 1, WHITE);
    text_center(x + 48, y - 7, "Save", 14, BOLD, WHITE);
}
static void footer(int w, int h) {
    rect(0, h - FOOT, w, FOOT, PAPER);
    rect(0, h - FOOT, w, 1, RULE);
    int y = h - FOOT / 2;
    char info[64];
    strfmt(info, sizeof(info), "%d word%s", words, words == 1 ? "" : "s");
    text(22, y - 7, info, 13, REG, SUB);
    int x = 22 + measure(info, 13, REG) + 13;
    disc(x, y, 2, MUTED);
    if (selected(sel)) strfmt(info, sizeof(info), "%d selected", high(sel) - low(sel));
    else strfmt(info, sizeof(info), "%d line%s", lines, lines == 1 ? "" : "s");
    text(x + 13, y - 7, info, 13, REG, SUB);
    const char *state = dirty ? "Unsaved changes" : changed_elsewhere ? "File changed" : !*filename ? "New file" :
        fs_persistent() ? "Saved" : "In memory";
    text_right(w - 22, y - 7, state, 13, REG, SUB);
    x = w - 34 - measure(state, 13, REG);
    if (dirty || changed_elsewhere || !*filename) disc(x, y, 4, dirty || changed_elsewhere ? 0xe89537 : MUTED);
    else {
        line(x - 5, y, x - 2, y + 3, 2, 0x269477);
        line(x - 2, y + 3, x + 4, y - 4, 2, 0x269477);
    }
}
static void draw_row(int r, int y, int active_row) {
    int start = starts[r], end = end_of(r);
    if (selected(sel) && high(sel) > start && low(sel) <= end) {
        int left = column(r, max(low(sel), start));
        int right = column(r, min(high(sel), end));
        if (high(sel) > end && newline(doc[end])) right += 7;
        if (right > left) rect(margin + left, y, right - left, LEADING, focused ? 0xd4e5ff : 0xe3e9f1);
    }
    /* A tab draws as four spaces. Never place a temporary zero in doc. */
    char row[MAX_SPAN + 1];
    int used = 0;
    for (int i = start; i < end; i++) {
        if (doc[i] == '\t') {
            for (int j = 0; j < 4; j++) row[used++] = ' ';
        } else row[used++] = doc[i];
    }
    row[used] = 0;
    text(margin, y + (LEADING - FONT) / 2, row, FONT, REG, INK);
    if (r == active_row && focused && caret && !selected(sel) && !dialog)
        rect(margin + column(r, sel.pos), y + 2, 2, LEADING - 4, BLUE);
}
static int field_width(int n) {
    char buf[FS_NAME + 1];
    memcpy(buf, field, n);
    buf[n] = 0;
    return measure(buf, 15, REG);
}
static int field_start(void) {
    return pop_left() + 36 - max(0, field_width(name_sel.pos) - (POP_W - 74));
}
static int field_hit(int x) {
    x -= field_start();
    int n = strlen(field), left = 0;
    for (int i = 0; i < n; i++) {
        int right = field_width(i + 1);
        if (2 * x < left + right) return i;
        left = right;
    }
    return n;
}
static void draw_dialog(void) {
    int x = pop_left(), y = pop_top(), w = POP_W, h = pop_height();
    blend(0, 0, width, height, NAVY, 64);
    for (int i = 10; i > 0; i -= 2)
        roundblend(x - i, y + 6 - i, w + 2*i, h + 2*i, 15 + i, NAVY, 9);
    roundrect(x, y, w, h, 15, WHITE);
    text(x + 24, y + 22, dialog == SWITCH ? "Save changes?" : "Save as", 20, BOLD, INK);
    if (dialog == NAME) {
        roundrect(x + 24, y + 58, w - 48, 38, 8, choice == 0 ? BLUE : RULE);
        roundrect(x + 26, y + 60, w - 52, 34, 7, WHITE);
        clip_push(x + 34, y + 62, w - 68, 30);
        int left = field_start(), a = field_width(low(name_sel)), b = field_width(high(name_sel));
        if (a < b) rect(left + a, y + 65, b - a, 24, 0xd4e5ff);
        else if (focused && caret && choice == 0) rect(left + a, y + 66, 2, 22, BLUE);
        text(left, y + 69, field, 15, REG, INK);
        clip_pop();
        text(x + 24, y + 106, *warning ? warning : "Choose a filename of up to 31 characters.",
             13, REG, *warning ? 0xc1394b : SUB);
    } else {
        text(x + 24, y + 56, "Discarding will remove your edits to this note.", 15, REG, SUB);
    }
    int by = y + h - 54;
    if (dialog == SWITCH) {
        if (hover(x + 24, by, 86, 32)) roundrect(x + 24, by, 86, 32, 8, 0xffedef);
        text_center(x + 67, by + 9, "Discard", 14, BOLD, 0xbe3648);
    }
    button(x + w - 204, by, 86, 32, "Cancel", false, false);
    button(x + w - 110, by, 86, 32, "Save", true, false);
    if (choice) outline(choice == 1 ? x + w - 207 : x + 21, by - 3, 92, 38, 10, BLUE);
}
void notes_draw(int w, int h) {
    rect(0, 0, w, h, WHITE);
    toolbar(w);
    int r = current_row();
    for (int i = 0; i < visible && first + i < rows; i++)
        draw_row(first + i, top + i * LEADING, r);
    if (!length && !dialog) text(margin + 4, top + 4, "Start writing", FONT, REG, 0x8798af);
    if (visible < rows) {
        bool hot = drag == SCROLL || hover(w - 17, BAR, 17, h - BAR - FOOT);
        roundrect(w - 12, thumb_top(), 6, thumb(), 3, hot ? 0x8da0bb : 0xc7d2e2);
    }
    footer(w, h);
    if (dialog) draw_dialog();
}

static void dialog_click(int x, int y, bool shift) {
    int l = pop_left(), t = pop_top(), by = t + pop_height() - 54;
    if (inside(x, y, l + POP_W - 204, by, 86, 32)) dismiss();
    else if (inside(x, y, l + POP_W - 110, by, 86, 32)) save();
    else if (dialog == SWITCH && inside(x, y, l + 24, by, 86, 32)) load(pending);
    else if (dialog == NAME && inside(x, y, l + 24, t + 58, POP_W - 48, 38)) {
        choice = 0;
        name_sel.pos = field_hit(x);
        if (!shift) name_sel.mark = name_sel.pos;
        drag = FIELD;
    }
}
static void thumb_move(int y) {
    int run = track() - thumb(), offset = clamp(y - grab - BAR - 12, 0, run);
    first = (offset * (rows - visible) + run / 2) / run;
}
static int mouse_row(int y) {
    return min(rows - 1, first + clamp((y - top) / LEADING, 0, visible - 1));
}
static void mouse_caret(int x, int y) {
    int r = mouse_row(y);
    sel.pos = hit(r, x - margin);
    if (y >= top + (rows - first) * LEADING) sel.pos = length;
    at_wrap = sel.pos == end_of(r);
    goal = -1;
}
static void mouse_down(int x, int y, bool shift) {
    typing = false;
    wake();
    if (dialog) { dialog_click(x, y, shift); return; }
    if (y < BAR) {
        char label[FS_NAME + 4];
        if (inside(x, y, 12, TOOL_Y, display_name(label), 32)) save_as("");
        else if (inside(x, y, width - 266, TOOL_Y, 32, 32)) undo(false);
        else if (inside(x, y, width - 230, TOOL_Y, 32, 32)) undo(true);
        else if (inside(x, y, width - 178, TOOL_Y, 72, 32)) notes_open(NEW);
        else if (inside(x, y, width - 96, TOOL_Y, 76, 32)) save();
        return;
    }
    if (y >= height - FOOT) return;
    if (x >= width - 17 && rows > visible) {
        drag = SCROLL;
        grab = y - thumb_top();
        if (grab < 0 || grab >= thumb()) { grab = thumb() / 2; thumb_move(y); }
        return;
    }
    mouse_caret(x, y);
    if (!shift) sel.mark = sel.pos;
    u32 now = millis();
    int r = mouse_row(y);
    if (!shift && click_at && now - click_at < 410 && abs(x - click_x) < 5 &&
        abs(y - click_y) < 5 && y >= top && y < top + (r - first + 1) * LEADING &&
        x >= margin && x < margin + column(r, end_of(r))) {
        /* Choose the glyph under the cursor, even in its right half. */
        int p = sel.pos;
        if (p > starts[r] && (p == end_of(r) || x < margin + column(r, p))) p--;
        int k = kind(doc[p]), a = p, b = p + 1;
        while (a && kind(doc[a - 1]) == k) a--;
        while (b < length && kind(doc[b]) == k) b++;
        sel = (Range){a, b};
        at_wrap = true;
        click_at = 0;
        return;
    }
    click_at = drag_at = now;
    click_x = drag_x = x;
    click_y = drag_y = y;
    drag = SELECT;
}
void notes_event(const Input *e, int w, int h) {
    if (width != w || height != h) { resize(w, h); drag = NO_DRAG; }
    switch (e->type) {
    case APP_OPEN:
        if (!opened) notes_open(fs_find("Welcome.txt"));
        break;
    case APP_FOCUS:
        focused = true;
        changed_elsewhere = *filename && !same_copy(fs_find(filename));
        wake();
        break;
    case APP_BLUR:
        focused = typing = false;
        drag = NO_DRAG;
        click_at = 0;
        break;
    case EV_KEY:
        if (e->mods & (MOD_ALT | MOD_SUPER)) break;
        drag = NO_DRAG;
        wake();
        keypress(e->key, e->ch, e->mods & MOD_CTRL, e->mods & MOD_SHIFT);
        break;
    case APP_SCROLL:
        if (!dialog && drag != SCROLL) {
            first = clamp(first - e->wheel * 3, 0, max(0, rows - visible));
            if (drag == SELECT) mouse_caret(e->x, e->y);
        }
        break;
    case APP_DOWN:
        if (e->button == 1) mouse_down(e->x, e->y, e->mods & MOD_SHIFT);
        break;
    case APP_MOVE:
        if (drag == SCROLL) thumb_move(e->y);
        else if (drag == FIELD) name_sel.pos = field_hit(e->x);
        else if (drag == SELECT) {
            drag_x = e->x;
            drag_y = e->y;
            if (abs(drag_x - click_x) > 4 || abs(drag_y - click_y) > 4) click_at = 0;
            mouse_caret(drag_x, drag_y);
            wake();
        }
        break;
    case APP_UP:
        if (e->button == 1) drag = NO_DRAG;
        break;
    }
}
void notes_tick(u32 now, bool active) {
    if (!active) return;
    if (drag == SELECT && now - drag_at >= 65) {
        int dy = drag_y < top ? -1 : drag_y >= top + visible * LEADING ? 1 : 0;
        int dest = clamp(first + dy, 0, max(0, rows - visible));
        if (first != dest) {
            first = dest;
            mouse_caret(drag_x, drag_y);
            redraw();
        }
        drag_at = now;
    }
    bool blink = dialog == EDIT ? !selected(sel) : dialog == NAME && !selected(name_sel);
    if (blink && now - blink_at >= 530) {
        caret = !caret;
        blink_at = now;
        redraw();
    }
}
