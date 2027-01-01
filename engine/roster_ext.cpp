// Roster extension for the Marvel Nemesis PC port: up to 9 new characters after the 18 retail ones.
// Records are the game's 0x47-byte roster entries {entity name[32], display text[32], stats[6], unlocked};
// the order table maps select order to record. New characters take records and order entries 19..18+n,
// as ImperfectLab does on GameCube (record 19, a filler copy of the Thing, is dropped).
#include "x86_recomp_shared.h"
#include "roster_ext.h"

extern "C" {
__declspec(dllimport) void* __stdcall CreateFileA(const char*, uint32_t, uint32_t, void*, uint32_t, uint32_t, void*);
__declspec(dllimport) int __stdcall ReadFile(void*, void*, uint32_t, uint32_t*, void*);
__declspec(dllimport) int __stdcall WriteFile(void*, const void*, uint32_t, uint32_t*, void*);
__declspec(dllimport) int __stdcall CloseHandle(void*);
__declspec(dllimport) uint32_t __stdcall GetModuleFileNameA(void*, char*, uint32_t);
__declspec(dllimport) uint32_t __stdcall GetLastError(void);
__declspec(dllimport) uint32_t __stdcall GetFileAttributesA(const char*);
__declspec(dllimport) void* __stdcall LoadLibraryA(const char*);      // v104: XInput, read directly (kernel32.def / .lib gained these two)
__declspec(dllimport) void* __stdcall GetProcAddress(void*, const char*);
__declspec(dllimport) unsigned long long __stdcall VirtualQuery(const void*, void*, unsigned long long);
uint32_t R_NORM = 0x480F80u, R_ALT = 0x481510u, R_ORD = 0x481AA0u, R_T = 20u, R_N18 = 18u;
uint32_t S_TBL = 0x481AF0u, S_N = 7u;
int roster_ready = 0;
}
X86_EXTERN_FUNC(sub_00318BF0);  // CRT malloc(size)
X86_EXTERN_FUNC(__imp__sub_000F2F90);
X86_EXTERN_FUNC(__imp__sub_0020CA00);
X86_EXTERN_FUNC(__imp__sub_000DB6E0);  // the human input's update: this(ecx) = human input
X86_EXTERN_FUNC(__imp__sub_00011E90);  // v83: HUD::LoadOverlays(page name) ret 4: packs the ovr_ pictures of one page
X86_EXTERN_FUNC(__imp__sub_00018F20);  // v83: HUD overlay players' update (this = HUD + 14784) ret 4
X86_EXTERN_FUNC(sub_00018720);
X86_EXTERN_FUNC(sub_0001A0F0);         // v85: track player reset (this = track)
X86_EXTERN_FUNC(sub_00020270);         // v85: quad build (this = instance + 16; page, x, y, w, h, 1, 1) ret 28
X86_EXTERN_FUNC(sub_0001FEC0);         // v85: quad uv (this = instance + 16; u0, v0, u1, v1)         // v83: overlay slot start (this = slot + 8; tracks, 2, flare sprite, record) ret 16
X86_EXTERN_FUNC(__imp__sub_0003A590);  // v82: tSimCamera draw (this = the camera)
X86_EXTERN_FUNC(__imp__sub_00038140);  // v81: tSimCamera::Update (this = the camera; flags, 15.0) ret 8
X86_EXTERN_FUNC(__imp__sub_00030BC0);  // the damage an actor takes from a hit type: this(ecx) = actor, (u8 type), result in st0
X86_EXTERN_FUNC(__imp__sub_0020A210);  // a model's draw: this(ecx) = model, (matrix*, flag)
X86_EXTERN_FUNC(__imp__sub_0020F7D0);
X86_EXTERN_FUNC(__imp__sub_0009F910);  // play a motion: this(ecx) = actor, (motion, 0 one-shot / 1 loop, ...) ret 0x18; GameCube fn_80097CE8
X86_EXTERN_FUNC(__imp__sub_000B2F70);
X86_EXTERN_FUNC(__imp__sub_000D05B0);  // v164: the wall attack state starts: this(ecx) = controller; picks the dive target [ctl+0x450] (an opponent >2 m below and >2 m out, else 40 m down and 40 m ahead) and plays motion 0x42 / 0x45 (power)
X86_EXTERN_FUNC(__imp__sub_000C5470);  // v156: which wall run a controller may start: this(ecx) = controller, ret 0 none, 1 along the wall (WallRunHoriz, state 0x19), 2 up it (WallRunVert, 0x1a)
X86_EXTERN_FUNC(__imp__sub_00040760);  // v133: a ray hit's owner: this(ecx) = hit result, reads [[ecx+0x30]+0x18] with no null check
X86_EXTERN_FUNC(__imp__sub_000BFB40);  // a controller's animation event: this(ecx) = controller, (from, event, value, value2) ret 0x10; GameCube fn_800CDF84
X86_EXTERN_FUNC(__imp__sub_00030B00);  // stop an actor's one-shot: this(ecx) = actor, (x) ret 4; GameCube fn_8009AEC8
X86_EXTERN_FUNC(__imp__sub_00045A60);  // add to an actor's rage: this(ecx) = actor, (f32) ret 4; GameCube fn_80086A2C
X86_EXTERN_FUNC(sub_000CCD90);
X86_EXTERN_FUNC(__imp__sub_000CCD90);   // a controller's launch: this(ecx) = controller, 4 args (lock-on, ...) ret 0x10; picks the target, then aims the projectile from its marker at it, or along the facing with none
X86_EXTERN_FUNC(__imp__sub_000CADF0);   // the launch's target pick in a cone in front: this(ecx) = controller, 5 args ret 0x14; 0 = none
X86_EXTERN_FUNC(sub_00096A40);  // is an action held: this(ecx) = controller, (action) ret 4; GameCube fn_800CC148  // a controller launches its picked projectile: this(ecx) = controller, (a, b, c, d) ret 0x10; GameCube fn_800F0C70  // was an action pressed: this(ecx) = controller, (action) ret 4; GameCube fn_800CC0BC  // a model's pose: this(ecx) = model, (matrices*, flag); GameCube fn_8019D5E0
X86_EXTERN_FUNC(__imp__sub_00278050);  // the game clock's frame update: this(ecx) = the clock (0x49E8E0)
X86_EXTERN_FUNC(__imp__sub_00063EB0);  // an entity's logic pass: this(ecx) = entity
X86_EXTERN_FUNC(__imp__sub_00063AC0);  // v183c: an entity's first update (walks [this+0x24])
X86_EXTERN_FUNC(__imp__sub_000640B0);  // an entity's pose pass: this(ecx) = entity
X86_EXTERN_FUNC(__imp__sub_002CEC40);
X86_EXTERN_FUNC(__imp__sub_000AB770);  // an entity from its handle (cdecl)
X86_EXTERN_FUNC(sub_000D8840);         // v100: a brain lets go of what it carries (thiscall brain, 1 unused arg, ret 4): clears +0xF8/+0xFC, +0x1A8 = 1
X86_EXTERN_FUNC(__imp__sub_0008D5D0);  // the AI enemy choice's skip test (cdecl brain actor, candidate): 1 = not an enemy
X86_EXTERN_FUNC(__imp__sub_0006FC40);  // the actor's target (thiscall actor): the brain's, else [actor+0x19C]
X86_EXTERN_FUNC(__imp__sub_00209FA0);
X86_EXTERN_FUNC(__imp__sub_000AE770);  // a model's fade: this(ecx) = model, (alpha, seconds)  // the Havok world's step: this(ecx) = world, (float seconds)

static const uint32_t NORM = 0x480F80u, ALT = 0x481510u, ORD = 0x481AA0u, REC = 0x47u;
static const int MAX_NEW = 27;   // the 15 x 3 select grid: 18 originals + 27
static char g_dir[600];
static char g_log[262144];
static uint32_t g_logn = 0;
static uint32_t g_logdone = 0; static int g_logwhole = 1;      // v180: bytes already in the log file / rewrite it whole next time

static uint32_t slen(const char* s) { uint32_t n = 0; while (s[n]) n++; return n; }
// v179: the log keeps going: when the 256 KB are full, the oldest lines after the first 48 KB (the start-up lines) are dropped
__attribute__((noinline)) static void log_room() {
    const uint32_t KEEP = 49152u; uint32_t from = KEEP + 65536u;
    while (from < g_logn && g_log[from - 1] != '\n') from++;
    if (from >= g_logn) { g_logn = KEEP; return; }
    const char* mk = "[... older lines dropped to make room ...]\r\n"; uint32_t m = 0; while (mk[m]) m++;
    uint32_t to = KEEP; for (uint32_t i = 0; i < m; i++) g_log[to++] = mk[i];
    for (uint32_t i = from; i < g_logn; i++) g_log[to++] = g_log[i];
    g_logn = to; g_logwhole = 1;
}
__attribute__((noinline)) static void logs(const char* s) { while (*s) { if (g_logn >= sizeof(g_log) - 1) log_room(); g_log[g_logn++] = *s++; } }
static void logn(uint32_t v) { char b[12]; int i = 11; b[i] = 0; do { b[--i] = (char)('0' + v % 10); v /= 10; } while (v); logs(b + i); }
static void logx(uint32_t v);
static void path(char* out, const char* rel) { uint32_t n = slen(g_dir); for (uint32_t i = 0; i < n; i++) out[i] = g_dir[i]; uint32_t j = 0; while (rel[j]) { out[n + j] = rel[j]; j++; } out[n + j] = 0; }
static int write_to(const char* p) {
    void* h = CreateFileA(p, 0x40000000u /*GENERIC_WRITE*/, 3, 0, 2 /*CREATE_ALWAYS*/, 0x80, 0);
    if (h == (void*)~(uintptr_t)0) return 0;
    uint32_t w; WriteFile(h, g_log, g_logn, &w, 0); CloseHandle(h); return 1;
}
// v180: Alex: "it chugged a little bit there and there was some slowdown". Every logged line rewrote the whole log file (up to
// 256 KB, on the OneDrive desktop) - dozens of times in one frame when shelves shatter. Now only the new lines are appended; the
// file is rewritten whole only after the log dropped its oldest lines (log_room) or if appending fails.
static int append_to(const char* p) {
    void* h = CreateFileA(p, 4u /*FILE_APPEND_DATA*/, 3, 0, 4 /*OPEN_ALWAYS*/, 0x80, 0);
    if (h == (void*)~(uintptr_t)0) return 0;
    uint32_t w = 0; int ok = WriteFile(h, g_log + g_logdone, g_logn - g_logdone, &w, 0) && w == g_logn - g_logdone; CloseHandle(h); return ok;
}
static void flush_log() {
    char p[700];
    if (g_dir[0]) { path(p, "logs\\roster.log");
        if (!g_logwhole && g_logdone <= g_logn) { if (g_logdone == g_logn || append_to(p)) { g_logdone = g_logn; return; } }
        if (write_to(p)) { g_logdone = g_logn; g_logwhole = 0; return; } logs("[logs folder failed, error "); logn(GetLastError()); logs("]\r\n"); path(p, "roster.log"); if (write_to(p)) return; }
    write_to("roster.log");
    write_to("C:\\Users\\Public\\roster.log");
}
static void dir_init() {
    if (g_dir[0]) return;
    uint32_t n = GetModuleFileNameA(0, g_dir, sizeof(g_dir) - 1);
    while (n > 0 && g_dir[n - 1] != '\\' && g_dir[n - 1] != '/') n--;
    g_dir[n] = 0;
}

static void z_init(X86Context& ctx, uint8_t* base);
static void gun_init();
static void laser_init();
static void health_init();
static void imp_init();
static uint32_t imp_play_set(uint8_t* base, uint32_t actor, uint32_t motion, uint32_t set);
static void health_tick(X86Context& ctx, uint8_t* base, uint32_t actor);
static void imp_frame(X86Context& ctx, uint8_t* base, uint32_t input);
static void laser_tick(X86Context& ctx, uint8_t* base, uint32_t actor);
static void air_tick(X86Context& ctx, uint8_t* base, uint32_t actor);
static void shield_init();
static void shield_tick(X86Context& ctx, uint8_t* base, uint32_t actor);
static void shield_pose(uint8_t* base, uint32_t model, uint32_t actor);
static int shield_away(uint8_t* base, uint32_t actor);
static void shield_release(uint32_t actor);
static int g_shn = 0;
struct Entry { char internal[32]; char display[32]; int8_t stats[6], alt[6]; };
static Entry g_e[MAX_NEW];
static int g_count = 0;
static void props_init(int count);

static int parse_stats(const char*& s, int8_t* v) {
    for (int i = 0; i < 6; i++) {
        int neg = 0, x = 0, any = 0;
        if (*s == '-') { neg = 1; s++; }
        while (*s >= '0' && *s <= '9') { x = x * 10 + (*s++ - '0'); any = 1; }
        if (!any) return 0;
        v[i] = (int8_t)(neg ? -x : x);
        if (i < 5) { if (*s != ',') return 0; s++; }
    }
    return 1;
}
static char up(char c);
static int field(const char*& s, char* out) {
    int n = 0;
    while (*s && *s != '\t' && *s != '\r' && *s != '\n') { if (n < 31) out[n++] = *s; s++; }
    for (int i = n; i < 32; i++) out[i] = 0;
    return n > 0;
}

// roster.txt: one character per line, tab separated: internal name, display name, stats (6 comma separated), alternate costume stats
static int read_roster(Entry* e) {
    char p[700]; path(p, "mods\\characters\\roster.txt");
    void* h = CreateFileA(p, 0x80000000u /*GENERIC_READ*/, 1, 0, 3 /*OPEN_EXISTING*/, 0x80, 0);
    if (h == (void*)~(uintptr_t)0) { logs("no mods\\characters\\roster.txt: retail roster\r\n"); return 0; }
    static char buf[8192]; uint32_t got = 0;
    ReadFile(h, buf, sizeof(buf) - 1, &got, 0); CloseHandle(h); buf[got] = 0;
    int n = 0; const char* s = buf;
    while (*s && n < MAX_NEW) {
        if (*s == '#' || *s == '\r' || *s == '\n') { while (*s && *s != '\n') s++; if (*s) s++; continue; }
        Entry& x = e[n];
        int ok = field(s, x.internal) && *s == '\t'; if (ok) s++;
        ok = ok && field(s, x.display) && *s == '\t'; if (ok) s++;
        ok = ok && parse_stats(s, x.stats) && *s == '\t'; if (ok) s++;
        ok = ok && parse_stats(s, x.alt);
        if (ok) { logs("character "); logn(19 + n); logs(": "); logs(x.internal); logs(" \""); logs(x.display); logs("\"\r\n"); n++; }
        else logs("skipped a malformed roster line\r\n");
        while (*s && *s != '\n') s++; if (*s) s++;
    }
    return n;
}

static uint32_t guest_malloc(X86Context& ctx, uint8_t* base, uint32_t size) {
    X86Context saved = ctx;
    X86_PUSH32(size);
    X86_PUSH32(0u);  // return address slot, popped by the callee's ret
    sub_00318BF0(ctx, base);
    uint32_t p = ctx.eax;
    ctx = saved;
    return p;
}

static void put_name(uint8_t* rec, const char* prefix, const char* internal, int cap) {
    char s[32]; int n = 0;
    for (int i = 0; prefix[i] && n < 31; i++) s[n++] = prefix[i];
    for (int i = 0; internal[i] && n < 31; i++) {
        char c = internal[i];
        if (c >= 'A' && c <= 'Z') c = (char)(c - 'A' + 'a');
        if (cap && i == 0 && c >= 'a' && c <= 'z') c = (char)(c - 'a' + 'A');
        s[n++] = c;
    }
    for (int i = 0; i < 32; i++) rec[i] = i < n ? (uint8_t)s[i] : 0;
}

// Turlin Engine: everything unlocked. Every time the game touches the roster (select screens, profile load, unlock checks)
// every character record (normal + alternate costume, +0x46) and every stage (0x481AF0, 7 x 65 B, +0x40) is set unlocked.
void unlock_all(uint8_t* base) {
    for (uint32_t i = 0; i < R_T; i++) { X86_MEM8(R_NORM + i * 0x47u + 0x46u) = 1; X86_MEM8(R_ALT + i * 0x47u + 0x46u) = 1; }
    for (uint32_t i = 0; i < S_N; i++) X86_MEM8(S_TBL + i * 65u + 0x40u) = 1;
}

// ---- stage slots ----
// The game's stage list (0x481AF0) is 7 records of 65 bytes {LOADSCREEN name[32] (as in clashMP.nsc), display text[32], unlocked}.
// Added stages are mods\Stages\*.stage files, read here at boot (the first chronicle load, before clashMP.nsc is opened), so a stage
// dropped into mods works on the next start with no installer run. A .stage file is a clashMP.nsc MISSION ... ENDMISSION block plus
// TEXT (venue-screen name), PREVIEW / LOADPIC (picture movies, .big) and THUMB (tile pictures, .xtile), file names in mods\Stages.
// This writes: mods\Misc\clashMP.nsc (the installer's turlin_backup\clashMP.base.nsc + the blocks), venues\l<slot>.big and
// lsx<slot>.big (the stage's pictures, or the installer's templates), and the tile pictures inside clashVenue_thumbs.big
// (turlin_backup\venue_tiles.txt names each slot's two picture records). Files are only rewritten when their bytes change.
// The list takes records 7..23 of a 24-record copy; the generated overrides read S_TBL / S_N.
extern "C" {
__declspec(dllimport) void* __stdcall FindFirstFileA(const char*, void*);
__declspec(dllimport) int __stdcall FindNextFileA(void*, void*);
__declspec(dllimport) int __stdcall FindClose(void*);
__declspec(dllimport) int __stdcall CreateDirectoryA(const char*, void*);
}
static const uint32_t S_STOCK = 7u, S_MAX = 24u, S_REC = 65u, S_ADD = S_MAX - S_STOCK;
struct Stage { char file[64], name[32], text[32], preview[64], loadpic[64], thumb[64]; char block[2048]; uint32_t blen; };
static Stage g_st[S_ADD]; static uint32_t g_stn = 0;   // g_stn (v140): the added stages in the list
static uint8_t g_fa[1u << 21], g_fb[1u << 21], g_fc[1u << 21];
static const uint32_t FBUF = 1u << 21;
__attribute__((noinline)) static uint32_t read_file(const char* p, uint8_t* buf, uint32_t cap) {   // bytes read; ~0 = missing / too big
    void* h = CreateFileA(p, 0x80000000u, 1, 0, 3, 0x80, 0);
    if (h == (void*)~(uintptr_t)0) return ~0u;
    uint32_t got = 0, n = 0;
    while (ReadFile(h, buf + got, cap - got, &n, 0) && n) { got += n; if (got >= cap) { CloseHandle(h); return ~0u; } }
    CloseHandle(h); return got;
}
__attribute__((noinline)) static int write_if_changed(const char* p, const uint8_t* d, uint32_t n) {   // 1 written, 0 unchanged, -1 failed
    uint32_t m = read_file(p, g_fc, FBUF);
    if (m == n) { uint32_t i = 0; while (i < n && g_fc[i] == d[i]) i++; if (i == n) return 0; }
    void* h = CreateFileA(p, 0x40000000u, 1, 0, 2, 0x80, 0);
    if (h == (void*)~(uintptr_t)0) {   // its folder may not be there yet (mods\\HUD, mods\\Misc ...): make the folders below the port's, try again
        char q[700]; uint32_t L = slen(p), from = slen(g_dir); if (L >= sizeof(q)) return -1;
        for (uint32_t i = 0; i <= L; i++) q[i] = p[i];
        for (uint32_t i = from; i < L; i++) if (q[i] == '\\' || q[i] == '/') { char c = q[i]; q[i] = 0; CreateDirectoryA(q, 0); q[i] = c; }
        h = CreateFileA(p, 0x40000000u, 1, 0, 2, 0x80, 0);
        if (h == (void*)~(uintptr_t)0) return -1;
    }
    uint32_t w = 0; int ok = WriteFile(h, d, n, &w, 0) && w == n; CloseHandle(h); return ok ? 1 : -1;
}
static char up(char c) { return c >= 'a' && c <= 'z' ? (char)(c - 32) : c; }
static int s_ieq(const char* a, const char* b) { while (*a && *b && up(*a) == up(*b)) { a++; b++; } return !*a && !*b; }
static void scpy(char* o, const char* s, uint32_t cap) { uint32_t i = 0; while (s[i] && i < cap - 1) { o[i] = s[i]; i++; } o[i] = 0; }
// a line's first two whitespace-separated words, and the rest after the first word (trimmed)
static void words(const char* l, uint32_t n, char* w1, char* w2, char* rest) {
    uint32_t i = 0, k;
    while (i < n && (l[i] == ' ' || l[i] == '\t')) i++;
    k = 0; while (i < n && l[i] != ' ' && l[i] != '\t' && k < 63) w1[k++] = l[i++]; w1[k] = 0;
    while (i < n && (l[i] == ' ' || l[i] == '\t')) i++;
    uint32_t r0 = i, e = n; while (e > r0 && (l[e - 1] == ' ' || l[e - 1] == '\t')) e--;
    k = 0; for (uint32_t j = r0; j < e && k < 63; j++) rest[k++] = l[j]; rest[k] = 0;
    k = 0; while (i < n && l[i] != ' ' && l[i] != '\t' && k < 63) w2[k++] = l[i++]; w2[k] = 0;
}
__attribute__((noinline)) static int parse_stage(const char* fname, Stage& st) {
    char p[700], rel[160] = "mods\\Stages\\"; uint32_t q = slen(rel); for (uint32_t i = 0; fname[i] && q < 158; i++) rel[q++] = fname[i]; rel[q] = 0;
    path(p, rel);
    uint32_t n = read_file(p, g_fa, 65536); if (n == ~0u) return 0;
    scpy(st.file, fname, 64); st.name[0] = st.text[0] = st.preview[0] = st.loadpic[0] = st.thumb[0] = 0; st.blen = 0;
    int inM = 0, done = 0;
    for (uint32_t i = 0; i < n;) {
        uint32_t e = i; while (e < n && g_fa[e] != '\n') e++;
        uint32_t le = e; if (le > i && g_fa[le - 1] == '\r') le--;
        const char* l = (const char*)g_fa + i; char w1[64], w2[64], rest[64]; words(l, le - i, w1, w2, rest);
        if (s_ieq(w1, "TEXT")) scpy(st.text, rest, 32);
        else if (s_ieq(w1, "PREVIEW")) scpy(st.preview, rest, 64);
        else if (s_ieq(w1, "LOADPIC")) scpy(st.loadpic, rest, 64);
        else if (s_ieq(w1, "THUMB")) scpy(st.thumb, rest, 64);
        else {
            if (s_ieq(w1, "MISSION") && !done) inM = 1;
            if (inM) { for (uint32_t j = i; j < le && st.blen < sizeof(st.block) - 3; j++) st.block[st.blen++] = (char)g_fa[j]; st.block[st.blen++] = '\r'; st.block[st.blen++] = '\n'; }
            if (inM && s_ieq(w1, "LOADSCREEN")) scpy(st.name, w2, 32);
            if (inM && s_ieq(w1, "ENDMISSION")) { inM = 0; done = 1; }
        }
        i = e + 1;
    }
    if (!done || !st.name[0]) { logs("stage file "); logs(fname); logs(": no complete MISSION ... LOADSCREEN ... ENDMISSION block, skipped\r\n"); return 0; }
    if (!st.text[0]) scpy(st.text, st.name, 32);
    return 1;
}
static uint32_t be32r(const uint8_t* d) { return ((uint32_t)d[0] << 24) | ((uint32_t)d[1] << 16) | ((uint32_t)d[2] << 8) | d[3]; }
static void be32w(uint8_t* d, uint32_t v) { d[0] = (uint8_t)(v >> 24); d[1] = (uint8_t)(v >> 16); d[2] = (uint8_t)(v >> 8); d[3] = (uint8_t)v; }
// a picture movie (.big) copied under another name: the files inside are named after the movie (l7.apt, l7.geo, ...)
__attribute__((noinline)) static uint32_t big_renamed(const uint8_t* s, uint32_t n, const char* stem, uint8_t* o, uint32_t cap) {
    if (n < 16 || s[0] != 'B' || s[1] != 'I' || s[2] != 'G' || s[3] != 'F') return 0;
    uint32_t cnt = be32r(s + 8), isz = be32r(s + 12), p = 16, sl = slen(stem);
    if (cnt > 64) return 0;
    uint32_t offs[64], sizes[64], nameAt[64], nameLen[64], ext[64];
    for (uint32_t i = 0; i < cnt; i++) {
        offs[i] = be32r(s + p); sizes[i] = be32r(s + p + 4); nameAt[i] = p + 8;
        uint32_t e = p + 8; while (e < n && s[e]) e++; nameLen[i] = e - (p + 8);
        uint32_t sl0 = 0; for (uint32_t k = 0; k < nameLen[i]; k++) if (s[nameAt[i] + k] == '/' || s[nameAt[i] + k] == '\\') sl0 = k + 1;
        uint32_t d = sl0; while (d < nameLen[i] && s[nameAt[i] + d] != '.') d++;
        ext[i] = d; nameAt[i] += 0; offs[i] = offs[i]; p = e + 1;
        if (offs[i] + sizes[i] > n) return 0;
        nameLen[i] |= sl0 << 16;
    }
    uint32_t tag = p, tagLen = isz > p ? isz - p : 0;
    uint32_t nisz = 16 + tagLen;
    for (uint32_t i = 0; i < cnt; i++) { uint32_t L = nameLen[i] & 0xFFFF, sl0 = nameLen[i] >> 16; nisz += 8 + sl0 + sl + (L - ext[i]) + 1; }
    uint32_t pos = nisz, w = 16, at[64];
    for (uint32_t i = 0; i < cnt; i++) { pos = (pos + 0x7F) & ~0x7Fu; at[i] = pos; pos += sizes[i]; }
    if (pos > cap) return 0;
    for (uint32_t i = 0; i < pos; i++) o[i] = 0;
    o[0] = 'B'; o[1] = 'I'; o[2] = 'G'; o[3] = 'F';
    for (uint32_t i = 0; i < cnt; i++) {
        uint32_t L = nameLen[i] & 0xFFFF, sl0 = nameLen[i] >> 16, a = nameAt[i];
        be32w(o + w, at[i]); be32w(o + w + 4, sizes[i]); w += 8;
        for (uint32_t k = 0; k < sl0; k++) o[w++] = s[a + k];
        for (uint32_t k = 0; k < sl; k++) o[w++] = (uint8_t)stem[k];
        for (uint32_t k = ext[i]; k < L; k++) o[w++] = s[a + k];
        o[w++] = 0;
    }
    for (uint32_t k = 0; k < tagLen; k++) o[w++] = s[tag + k];
    for (uint32_t i = 0; i < cnt; i++) for (uint32_t k = 0; k < sizes[i]; k++) o[at[i] + k] = s[offs[i] + k];
    be32w(o + 8, cnt); be32w(o + 12, nisz);
    o[4] = (uint8_t)pos; o[5] = (uint8_t)(pos >> 8); o[6] = (uint8_t)(pos >> 16); o[7] = (uint8_t)(pos >> 24);   // total size, little endian
    return pos;
}
__attribute__((noinline)) static void stage_picture(const char* packFile, const char* templ, const char* dstRel, const char* stem, uint32_t slot) {
    char src[700], dst[700], rel[200];
    uint32_t n = ~0u;
    if (packFile[0]) { scpy(rel, "mods\\Stages\\", 200); uint32_t q = slen(rel); for (uint32_t i = 0; packFile[i] && q < 198; i++) rel[q++] = packFile[i]; rel[q] = 0; path(src, rel); n = read_file(src, g_fa, FBUF); if (n == ~0u) { logs("  missing "); logs(rel); logs("\r\n"); } }
    if (n == ~0u) { path(src, templ); n = read_file(src, g_fa, FBUF); }
    if (n == ~0u) { logs("  no picture for slot "); logn(slot); logs(" (run the Turlin Engine installer)\r\n"); return; }
    uint32_t m = big_renamed(g_fa, n, stem, g_fb, FBUF);
    if (!m) { logs("  not a picture movie: "); logs(src); logs("\r\n"); return; }
    path(dst, dstRel);
    int r = write_if_changed(dst, g_fb, m);
    if (r < 0) { logs("  could not write "); logs(dstRel); logs("\r\n"); }
}
// the record named `id` in the image bank (.xsh) inside a movie (.big): offsets of its 8-bit pixels and palette
__attribute__((noinline)) static int tile_record(const uint8_t* big, uint32_t n, uint32_t id, uint32_t& pix, uint32_t& pal) {
    uint32_t cnt = be32r(big + 8), p = 16, xo = 0, xs = 0;
    for (uint32_t i = 0; i < cnt && p < n; i++) {
        uint32_t off = be32r(big + p), sz = be32r(big + p + 4), e = p + 8; while (e < n && big[e]) e++;
        if (e - p - 8 >= 4 && big[e - 4] == '.' && big[e - 3] == 'x' && big[e - 2] == 's' && big[e - 1] == 'h') { xo = off; xs = sz; }
        p = e + 1;
    }
    if (!xs) return 0;
    const uint8_t* x = big + xo; char want[12]; { char b[12]; int k = 11; b[k] = 0; uint32_t v = id; do { b[--k] = (char)('0' + v % 10); v /= 10; } while (v); scpy(want, b + k, 12); }
    uint32_t c2 = be32r(x + 8), q = 16;
    for (uint32_t i = 0; i < c2 && q < xs; i++) {
        uint32_t off = be32r(x + q), e = q + 8; while (e < xs && x[e]) e++;
        if (s_ieq((const char*)x + q + 8, want)) {
            uint32_t r = xo + off, b = 0; pix = pal = 0;
            for (int k = 0; k < 4; k++) {
                const uint8_t* h = big + r + b; uint32_t nx = h[4] | (h[5] << 8) | (h[6] << 16) | ((uint32_t)h[7] << 24), po = h[8] | (h[9] << 8) | (h[10] << 16) | ((uint32_t)h[11] << 24);
                uint32_t w = h[0x18] | (h[0x19] << 8), hh = h[0x1C] | (h[0x1D] << 8);
                if (h[0] == 0x7B && w == 128 && hh == 128) pix = r + b + po;
                if (h[0] == 0x2A && w == 256) pal = r + b + po;
                if (!nx) break; b += nx;
            }
            return pix && pal && pix + 16384 <= n && pal + 1024 <= n;
        }
        q = e + 1;
    }
    return 0;
}
__attribute__((noinline)) static void stage_tiles(uint32_t nst) {
    char p[700]; path(p, "turlin_backup\\venue_tiles.txt");
    static uint8_t tl[4096]; uint32_t tn = read_file(p, tl, sizeof(tl) - 1); if (tn == ~0u) { logs("  no turlin_backup\\venue_tiles.txt: tiles keep their pictures\r\n"); return; } tl[tn] = 0;
    char tp[700]; path(tp, "mods\\Apt\\clash\\screens\\clashVenue_thumbs.big");
    uint32_t n = read_file(tp, g_fb, FBUF); if (n == ~0u) { logs("  no clashVenue_thumbs.big in mods\r\n"); return; }
    static uint8_t ph[4 + 2 * 17408]; char pp[700]; path(pp, "turlin_backup\\tile_placeholder.xtile");
    uint32_t phn = read_file(pp, ph, sizeof(ph) + 1);
    int changed = 0; const char* s = (const char*)tl;
    while (*s) {
        uint32_t v[3] = { 0, 0, 0 }; int k = 0;
        while (*s && *s != '\n' && k < 3) { while (*s == ' ' || *s == '\t') s++; if (*s < '0' || *s > '9') break; while (*s >= '0' && *s <= '9') v[k] = v[k] * 10 + (uint32_t)(*s++ - '0'); k++; }
        while (*s && *s != '\n') s++; if (*s) s++;
        if (k != 3 || v[0] < S_STOCK || v[0] >= S_MAX) continue;
        uint32_t i = v[0] - S_STOCK; const uint8_t* src = 0;
        static uint8_t xt[4 + 2 * 17408];
        if (i < nst && g_st[i].thumb[0]) {
            char rel[200] = "mods\\Stages\\", sp[700]; uint32_t q = slen(rel); for (uint32_t j = 0; g_st[i].thumb[j] && q < 198; j++) rel[q++] = g_st[i].thumb[j]; rel[q] = 0;
            path(sp, rel); uint32_t m = read_file(sp, xt, sizeof(xt) + 1);
            if (m == sizeof(xt) && xt[0] == 'X' && xt[1] == 'T' && xt[2] == 'L' && xt[3] == '1') src = xt;
            else { logs("  "); logs(rel); logs(": not a tile picture file (.xtile)\r\n"); }
        }
        if (!src && phn == sizeof(ph) && ph[0] == 'X') src = ph;
        if (!src) continue;
        for (int side = 0; side < 2; side++) {
            uint32_t pix, pal;
            if (!tile_record(g_fb, n, v[1 + side], pix, pal)) { logs("  tile picture "); logn(v[1 + side]); logs(" not found in clashVenue_thumbs.big\r\n"); continue; }
            const uint8_t* d = src + 4 + side * 17408;
            for (uint32_t j = 0; j < 1024; j++) if (g_fb[pal + j] != d[j]) { g_fb[pal + j] = d[j]; changed = 1; }
            for (uint32_t j = 0; j < 16384; j++) if (g_fb[pix + j] != d[1024 + j]) { g_fb[pix + j] = d[1024 + j]; changed = 1; }
        }
    }
    if (changed && write_if_changed(tp, g_fb, n) < 0) logs("  could not write clashVenue_thumbs.big\r\n");
}
__attribute__((noinline)) static void stage_init(X86Context& ctx, uint8_t* base) {
    // 1. mods\Stages\*.stage, in file-name order
    char p[700]; path(p, "mods\\Stages\\*.stage");
    static uint8_t fd[600]; static char names[S_ADD + 8][64]; uint32_t nn = 0;
    void* h = FindFirstFileA(p, fd);
    if (h != (void*)~(uintptr_t)0) {
        do { if (!(fd[0] & 0x10) && nn < S_ADD + 8) scpy(names[nn++], (const char*)fd + 44, 64); } while (FindNextFileA(h, fd));
        FindClose(h);
    }
    for (uint32_t i = 1; i < nn; i++) for (uint32_t j = i; j > 0; j--) {   // case-insensitive sort
        const char *a = names[j - 1], *b = names[j]; uint32_t k = 0; while (a[k] && up(a[k]) == up(b[k])) k++;
        if (up(a[k]) > up(b[k])) { char t[64]; scpy(t, a, 64); scpy(names[j - 1], b, 64); scpy(names[j], t, 64); } else break;
    }
    uint32_t n = 0;
    for (uint32_t i = 0; i < nn && n < S_ADD; i++) {
        if (!parse_stage(names[i], g_st[n])) continue;
        int dup = 0; for (uint32_t j = 0; j < n; j++) if (s_ieq(g_st[j].name, g_st[n].name)) dup = 1;
        for (uint32_t j = 0; j < S_STOCK; j++) if (s_ieq((const char*)(base + 0x481AF0u + j * S_REC), g_st[n].name)) dup = 1;
        if (dup) { logs("stage file "); logs(names[i]); logs(": stage "); logs(g_st[n].name); logs(" is already in the list, skipped\r\n"); continue; }
        logs("stage "); logn(S_STOCK + n); logs(": "); logs(g_st[n].name); logs(" \""); logs(g_st[n].text); logs("\" ("); logs(names[i]); logs(")\r\n");
        n++;
    }
    g_stn = n;
    if (nn > S_ADD) logs("more stage files than free slots: the rest are skipped\r\n");
    // 2. clashMP.nsc = the installer's base + the added missions
    char bp[700]; path(bp, "turlin_backup\\clashMP.base.nsc");
    uint32_t bn = read_file(bp, g_fb, FBUF - 65536);
    if (bn == ~0u) logs("no turlin_backup\\clashMP.base.nsc: run the Turlin Engine installer (added stages can't load)\r\n");
    else {
        while (bn && (g_fb[bn - 1] == ' ' || g_fb[bn - 1] == '\t' || g_fb[bn - 1] == '\r' || g_fb[bn - 1] == '\n' || g_fb[bn - 1] == 0x1A)) bn--;
        uint32_t base_n = bn; int head = 0;
        for (uint32_t k = 0; k < n; k++) {
            int have = 0;   // a LOADSCREEN line in the base with this name
            for (uint32_t i = 0; i < base_n && !have;) {
                uint32_t e = i; while (e < base_n && g_fb[e] != '\n') e++;
                uint32_t le = e; if (le > i && g_fb[le - 1] == '\r') le--;
                char w1[64], w2[64], rest[64]; words((const char*)g_fb + i, le - i, w1, w2, rest);
                if (s_ieq(w1, "LOADSCREEN") && s_ieq(w2, g_st[k].name)) have = 1;
                i = e + 1;
            }
            if (have) continue;
            const char* hd = head ? "\r\n" : "\r\n\r\n// ---- added by Turlin Engine from mods\\Stages ----\r\n"; head = 1;
            for (uint32_t i = 0; hd[i]; i++) g_fb[bn++] = (uint8_t)hd[i];
            for (uint32_t i = 0; i < g_st[k].blen && bn < FBUF; i++) g_fb[bn++] = (uint8_t)g_st[k].block[i];
        }
        if (!head) { g_fb[bn++] = '\r'; g_fb[bn++] = '\n'; }
        char np[700]; path(np, "mods\\Misc\\clashMP.nsc");
        int r = write_if_changed(np, g_fb, bn);
        logs(r > 0 ? "clashMP.nsc updated\r\n" : r == 0 ? "" : "could not write mods\\Misc\\clashMP.nsc\r\n");
    }
    // 3. pictures: venue preview, load screen, tile
    for (uint32_t k = 0; k < n; k++) {
        uint32_t slot = S_STOCK + k; char rel[120], stem[16];
        char num[4] = { (char)(slot >= 10 ? '0' + slot / 10 : '0' + slot), (char)(slot >= 10 ? '0' + slot % 10 : 0), 0, 0 };
        scpy(stem, "l", 16); scpy(stem + 1, num, 8); scpy(rel, "mods\\Apt\\clash\\venues\\", 120); scpy(rel + slen(rel), stem, 30); scpy(rel + slen(rel), ".big", 8);
        stage_picture(g_st[k].preview, "turlin_backup\\stage_preview.big", rel, stem, slot);
        scpy(stem, "lsx", 16); scpy(stem + 3, num, 8); scpy(rel, "mods\\Apt\\clash\\venues\\", 120); scpy(rel + slen(rel), stem, 30); scpy(rel + slen(rel), ".big", 8);
        stage_picture(g_st[k].loadpic, "turlin_backup\\stage_load.big", rel, stem, slot);
    }
    stage_tiles(n);
    if (!n) { logs("no added stages (mods\\Stages\\*.stage)\r\n"); return; }
    // 4. the stage list
    uint32_t q = guest_malloc(ctx, base, S_MAX * S_REC + 16u);
    if (!q) { logs("guest malloc failed: 7 stock stages\r\n"); return; }
    for (uint32_t k = 0; k < S_MAX * S_REC; k++) X86_MEM8(q + k) = k < S_STOCK * S_REC ? X86_MEM8(0x481AF0u + k) : 0;
    for (uint32_t i = 0; i < n; i++) {
        uint8_t* r = X86_PTR(uint8_t, q + (S_STOCK + i) * S_REC);
        for (int k = 0; k < 32; k++) { r[k] = (uint8_t)g_st[i].name[k]; r[32 + k] = (uint8_t)g_st[i].text[k]; }
        r[31] = 0; r[63] = 0; r[64] = 1;
    }
    S_TBL = q; S_N = S_STOCK + n;
    logs("stage list at "); logn(q); logs(", stages "); logn(S_N); logs("\r\n");
}
// ---- the character-select screens (v46) ----
// The engine owns the select-screen files. The installer builds them once as templates (turlin_backup\select\): the wide grid with
// every added slot (select ids 18..44) wired as if it had a character, and what differs per character left as placeholders -
// see turlin__select.js. Here, at every start (before the game opens main.big), the placeholders are filled from the roster:
//   main.big, mainBE.big           names (the text TURLIN_NAME_<id>...), colours (constant 0x7E5C0000 | id), count (0x7E5E0000)
//   screens\clashCharSelect.big    ready voices (constant 0x7E5A0000 | id; 0 = none)
//   mods\Sounds\SFX_FE.abk          the characters' own ready voices (<internal>_voice.ima, vox_join)
//   screens\clashCharSelect_thumbs.big   each slot's two tile picture records (tiles.txt: id, record, record, length)
//   portraits\c<id>_p0, c<id>_p1, ccs<id>, csm<id>, cvs<id>, cvs<id>_alt   the character's files under the slot's name
// A character's part is in mods\characters\: <internal>.character (COLOR n, VOICE n), <internal>_tile.ctile ('CTL1', u32 record
// length, two records), <internal>_p0.big, _p1.big, _ccs.big, _csm.big, _vs.big, _vs_alt.big. The name comes from roster.txt.
// An empty slot gets the see-through tile and the blank portraits; a character without a portrait file of its own keeps whatever
// the slot's file is (an export from an ImperfectLab older than 1.81 wrote the slot's files itself).
static const uint32_t SEL_NEW = 18u, SEL_SLOTS = 45u, SEL_VOICE = 0x7E5A0000u, SEL_COLOR = 0x7E5C0000u, SEL_MAX = 0x7E5E0000u, SEL_NAME = 31u;
static uint32_t le32r(const uint8_t* d) { return d[0] | (d[1] << 8) | (d[2] << 16) | ((uint32_t)d[3] << 24); }
static void le32w(uint8_t* d, uint32_t v) { d[0] = (uint8_t)v; d[1] = (uint8_t)(v >> 8); d[2] = (uint8_t)(v >> 16); d[3] = (uint8_t)(v >> 24); }
static void sel_num(char* o, uint32_t v) { char b[12]; int k = 11; b[k] = 0; do { b[--k] = (char)('0' + v % 10); v /= 10; } while (v); scpy(o, b + k, 12); }
static void sel_cat(char* o, const char* s, uint32_t cap) { scpy(o + slen(o), s, cap - slen(o)); }
// every integer constant (an 8-byte item: type 7, value) of this value becomes `to`; returns how many
__attribute__((noinline)) static uint32_t sel_const(uint8_t* b, uint32_t n, uint32_t value, uint32_t to) {
    uint32_t c = 0;
    for (uint32_t o = 4; o + 4 <= n; o += 4) if (le32r(b + o) == value && le32r(b + o - 4) == 7u) { le32w(b + o, to); c++; }
    return c;
}
__attribute__((noinline)) static uint32_t sel_name(uint8_t* b, uint32_t n, uint32_t id, const char* name) {
    char ph[40] = "TURLIN_NAME_"; sel_num(ph + 12, id);
    uint32_t L = slen(ph), c = 0; while (L < SEL_NAME) ph[L++] = '_'; ph[L] = 0;
    for (uint32_t o = 0; o + SEL_NAME < n; o++) {
        if (b[o] != 'T' || b[o + 1] != 'U') continue;
        uint32_t k = 0; while (k < SEL_NAME && b[o + k] == (uint8_t)ph[k]) k++;
        if (k < SEL_NAME) continue;
        uint32_t m = 0; while (name[m] && m < SEL_NAME) { b[o + m] = (uint8_t)name[m]; m++; }
        while (m <= SEL_NAME) b[o + m++] = 0;
        c++;
    }
    return c;
}
static uint32_t sel_uint(const char* s) {
    uint32_t v = 0;
    if (s[0] == '0' && (s[1] == 'x' || s[1] == 'X')) { for (s += 2; *s; s++) { char ch = up(*s); if (ch >= '0' && ch <= '9') v = v * 16 + (uint32_t)(ch - '0'); else if (ch >= 'A' && ch <= 'F') v = v * 16 + (uint32_t)(ch - 'A' + 10); else break; } return v; }
    while (*s >= '0' && *s <= '9') v = v * 10 + (uint32_t)(*s++ - '0');
    return v;
}
struct SelChar { uint32_t color, voice; int tint; uint32_t tint_add1, tint_mul3, tint_add3; };
// v181: .character "TINT <rgb> [<mult rgb> <add rgb>]" (hex): the select screen's background colour behind this character
// (Punisher: TINT A81C1C 3F3F3F 8E2222 = red). With one number the rest follow from it (mult 3F3F3F, add 85 %).
static uint32_t tint_hex(const char*& s) {
    while (*s == ' ' || *s == '\t') s++;
    if (*s == '#') s++; if (s[0] == '0' && (s[1] == 'x' || s[1] == 'X')) s += 2;
    uint32_t v = 0; int n = 0;
    for (;; s++, n++) { char c = up(*s); if (c >= '0' && c <= '9') v = v * 16u + (uint32_t)(c - '0'); else if (c >= 'A' && c <= 'F') v = v * 16u + (uint32_t)(c - 'A' + 10); else break; }
    return n ? (v & 0xFFFFFFu) : 0xFFFFFFFFu;
}
static SelChar g_sel[MAX_NEW];
__attribute__((noinline)) static void sel_character(const char* internal, SelChar& c) {
    char rel[120] = "mods\\characters\\", p[700]; sel_cat(rel, internal, 100); sel_cat(rel, ".character", 120);
    c.color = 0xFFFFFFu; c.voice = 0; c.tint = 0;
    path(p, rel); uint32_t n = read_file(p, g_fa, 65536); if (n == ~0u) return;
    for (uint32_t i = 0; i < n;) {
        uint32_t e = i; while (e < n && g_fa[e] != '\n') e++;
        uint32_t le = e; if (le > i && g_fa[le - 1] == '\r') le--;
        char w1[64], w2[64], rest[64]; words((const char*)g_fa + i, le - i, w1, w2, rest);
        if (s_ieq(w1, "COLOR")) c.color = sel_uint(w2) & 0xFFFFFFu;
        else if (s_ieq(w1, "VOICE")) c.voice = sel_uint(w2);
        else if (s_ieq(w1, "TINT")) {
            const char* q = rest; uint32_t a = tint_hex(q), m = tint_hex(q), b = tint_hex(q);
            if (a != 0xFFFFFFFFu) {
                if (m == 0xFFFFFFFFu || b == 0xFFFFFFFFu) { m = 0x3F3F3Fu; b = 0; for (int k = 0; k < 24; k += 8) b |= ((((a >> k) & 0xFFu) * 85u / 100u) & 0xFFu) << k; }
                c.tint = 1; c.tint_add1 = a; c.tint_mul3 = m; c.tint_add3 = b;
            }
        }
        i = e + 1;
    }
}
// a movie template with its placeholders filled, written to mods when it differs; kind 0 = main / mainBE, 1 = the select screen
__attribute__((noinline)) static void sel_movie(const char* templ, const char* dst, int kind, const Entry* e, uint32_t count) {
    char p[700]; path(p, templ);
    uint32_t n = read_file(p, g_fb, FBUF);
    if (n == ~0u) { logs("select screen: no "); logs(templ); logs(" (run the Turlin Engine installer)\r\n"); return; }
    uint32_t bad = 0;
    for (uint32_t id = SEL_NEW; id < SEL_SLOTS; id++) {
        uint32_t i = id - SEL_NEW; int has = i < count;
        if (kind == 0) {
            if (!sel_name(g_fb, n, id, has ? e[i].display : "")) bad++;
            if (!sel_const(g_fb, n, SEL_COLOR | id, has ? g_sel[i].color : 0xFFFFFFu)) bad++;
        } else if (!sel_const(g_fb, n, SEL_VOICE | id, has ? g_sel[i].voice : 0u)) bad++;
    }
    if (kind == 0 && sel_const(g_fb, n, SEL_MAX, SEL_NEW + count) != 1u) bad++;
    if (bad) { logs("select screen: "); logs(templ); logs(" is not a template of this engine (run the Turlin Engine installer)\r\n"); return; }
    path(p, dst);
    int r = write_if_changed(p, g_fb, n);
    if (r > 0) { logs("select screen: wrote "); logs(dst); logs("\r\n"); }
    else if (r < 0) { logs("select screen: could not write "); logs(dst); logs("\r\n"); }
}
// where the record named `id` of the image bank (.xsh) inside a movie (.big) starts; 0 = not there
__attribute__((noinline)) static uint32_t sel_record(const uint8_t* big, uint32_t n, uint32_t id) {
    uint32_t cnt = be32r(big + 8), p = 16, xo = 0, xs = 0;
    for (uint32_t i = 0; i < cnt && p < n; i++) {
        uint32_t off = be32r(big + p), sz = be32r(big + p + 4), e = p + 8; while (e < n && big[e]) e++;
        if (e - p - 8 >= 4 && big[e - 4] == '.' && up((char)big[e - 3]) == 'X' && up((char)big[e - 2]) == 'S' && up((char)big[e - 1]) == 'H') { xo = off; xs = sz; }
        p = e + 1;
    }
    if (!xs || xo + xs > n) return 0;
    const uint8_t* x = big + xo; char want[12]; sel_num(want, id);
    uint32_t c2 = be32r(x + 8), q = 16;
    for (uint32_t i = 0; i < c2 && q + 9 < xs; i++) {
        uint32_t off = be32r(x + q), e = q + 8; while (e < xs && x[e]) e++;
        if (s_ieq((const char*)x + q + 8, want)) return off < xs ? xo + off : 0;
        q = e + 1;
    }
    return 0;
}
__attribute__((noinline)) static void sel_tiles(const Entry* e, uint32_t count) {
    char p[700]; path(p, "turlin_backup\\select\\tiles.txt");
    static uint8_t tl[4096]; uint32_t tn = read_file(p, tl, sizeof(tl) - 1);
    if (tn == ~0u) { logs("select screen: no turlin_backup\\select\\tiles.txt (run the Turlin Engine installer)\r\n"); return; } tl[tn] = 0;
    path(p, "turlin_backup\\select\\thumbs.big");
    uint32_t n = read_file(p, g_fb, FBUF); if (n == ~0u) { logs("select screen: no turlin_backup\\select\\thumbs.big\r\n"); return; }
    static uint8_t ph[65536], ct[65536];
    path(p, "turlin_backup\\select\\placeholder.ctile"); uint32_t phn = read_file(p, ph, sizeof(ph));
    const char* s = (const char*)tl; uint32_t own = 0;
    while (*s) {
        uint32_t v[4] = { 0, 0, 0, 0 }; int k = 0;
        while (*s && *s != '\n' && k < 4) { while (*s == ' ' || *s == '\t') s++; if (*s < '0' || *s > '9') break; while (*s >= '0' && *s <= '9') v[k] = v[k] * 10 + (uint32_t)(*s++ - '0'); k++; }
        while (*s && *s != '\n') s++; if (*s) s++;
        if (k != 4 || v[0] < SEL_NEW || v[0] >= SEL_SLOTS || !v[3]) continue;
        uint32_t i = v[0] - SEL_NEW, len = v[3]; const uint8_t* src = 0;
        if (i < count) {
            char rel[120] = "mods\\characters\\", sp[700]; sel_cat(rel, e[i].internal, 100); sel_cat(rel, "_tile.ctile", 120);
            path(sp, rel); uint32_t m = read_file(sp, ct, sizeof(ct));
            if (m != ~0u) {
                if (m == 8u + 2u * len && ct[0] == 'C' && ct[1] == 'T' && ct[2] == 'L' && ct[3] == '1' && le32r(ct + 4) == len) { src = ct; own++; }
                else { logs("select screen: "); logs(rel); logs(" is not a tile for this game's select screen\r\n"); }
            }
        }
        if (!src && phn == 8u + 2u * len && ph[0] == 'C' && le32r(ph + 4) == len) src = ph;
        if (!src) continue;
        for (uint32_t side = 0; side < 2; side++) {
            uint32_t at = sel_record(g_fb, n, v[1 + side]); const uint8_t* d = src + 8 + side * len;
            // the record must be the same kind of picture: type, next-block offset, width, height
            if (!at || at + len > n || g_fb[at] != d[0] || le32r(g_fb + at + 4) != le32r(d + 4) || le32r(g_fb + at + 0x18) != le32r(d + 0x18) || le32r(g_fb + at + 0x1C) != le32r(d + 0x1C)) {
                logs("select screen: tile picture "); logn(v[1 + side]); logs(" of slot "); logn(v[0]); logs(" does not fit\r\n"); continue;
            }
            for (uint32_t j = 0; j < len; j++) g_fb[at + j] = d[j];
        }
    }
    path(p, "mods\\Apt\\clash\\screens\\clashCharSelect_thumbs.big");
    int r = write_if_changed(p, g_fb, n);
    if (r > 0) { logs("select screen: wrote the tiles ("); logn(own); logs(" of the characters' own)\r\n"); }
    else if (r < 0) logs("select screen: could not write clashCharSelect_thumbs.big\r\n");
}
struct SelKind { const char* suffix; const char* pre; const char* post; const char* blank; };
static const SelKind SEL_KINDS[6] = {
    { "_p0.big", "c", "_p0", "turlin_backup\\select\\blank_p0.big" }, { "_p1.big", "c", "_p1", "turlin_backup\\select\\blank_p1.big" },
    { "_ccs.big", "ccs", "", "turlin_backup\\select\\blank_ccs.big" }, { "_csm.big", "csm", "", "turlin_backup\\select\\blank_csm.big" },
    { "_vs.big", "cvs", "", 0 }, { "_vs_alt.big", "cvs", "_alt", 0 } };
__attribute__((noinline)) static void sel_portraits(const Entry* e, uint32_t count) {
    uint32_t wrote = 0, kept = 0;
    for (int k = 0; k < 6; k++) {
        const SelKind& K = SEL_KINDS[k];
        for (uint32_t id = SEL_NEW; id < SEL_SLOTS; id++) {
            uint32_t i = id - SEL_NEW, n = ~0u; char p[700], stem[24], num[12], rel[120];
            if (i < count) {
                scpy(rel, "mods\\characters\\", 120); sel_cat(rel, e[i].internal, 100); sel_cat(rel, K.suffix, 120);
                path(p, rel); n = read_file(p, g_fa, FBUF);
                if (n == ~0u) { kept++; continue; }          // none of its own: the slot's file stays (an older export's)
            } else {
                if (!K.blank) continue;
                path(p, K.blank); n = read_file(p, g_fa, FBUF);
                if (n == ~0u) continue;
            }
            sel_num(num, id); scpy(stem, K.pre, 24); sel_cat(stem, num, 24); sel_cat(stem, K.post, 24);
            uint32_t m = big_renamed(g_fa, n, stem, g_fb, FBUF);
            if (!m) { logs("select screen: not a picture movie for slot "); logn(id); logs(K.suffix); logs("\r\n"); continue; }
            scpy(rel, "mods\\Apt\\clash\\portraits\\", 120); sel_cat(rel, stem, 120); sel_cat(rel, ".big", 120);
            path(p, rel);
            int r = write_if_changed(p, g_fb, m);
            if (r > 0) wrote++; else if (r < 0) { logs("select screen: could not write "); logs(rel); logs("\r\n"); }
        }
    }
    if (wrote) { logs("select screen: "); logn(wrote); logs(" portrait file(s) written\r\n"); }
    if (kept) { logs("select screen: "); logn(kept); logs(" portrait file(s) left as they are (the character brings none of its own)\r\n"); }
}
// v181: the background tint (apt\clash\gamelib\bg_main.big): the installer's template has a frame for every added id 22-45 with
// placeholder colours 0x7E61/62/63 << 16 | id (sprites 11 and 16: two of each); filled here (TINT or grey) and written to mods.
__attribute__((noinline)) static void sel_bgtint(uint32_t count) {
    char p[700]; path(p, "turlin_backup\\select\\bg_main.big");
    uint32_t n = read_file(p, g_fb, FBUF);
    if (n == ~0u) { logs("select screen: no background tint template (run the Turlin Engine installer): mods\\Apt\\clash\\gamelib\\bg_main.big left as it is\r\n"); return; }
    uint32_t done = 0, tinted = 0;
    for (uint32_t o = 0; o + 4 <= n; o++) {
        uint32_t v = le32r(g_fb + o), hi = v >> 16, id = v & 0xFFFFu;
        if (hi < 0x7E61u || hi > 0x7E63u || id < 22u || id > 45u) continue;
        uint32_t i = id - SEL_NEW; const SelChar* c = (i < count && g_sel[i].tint) ? &g_sel[i] : 0;
        uint32_t w = hi == 0x7E61u ? (c ? c->tint_add1 : 0x979797u) : hi == 0x7E62u ? (0xFF000000u | (c ? c->tint_mul3 : 0x6B6B6Bu)) : (c ? c->tint_add3 : 0x6A6A6Au);
        le32w(g_fb + o, w); done++; if (c && hi == 0x7E61u) tinted++;
        o += 3;
    }
    if (done != 6u * 24u) { logs("select screen: the background tint template is not this engine's (run the Turlin Engine installer)\r\n"); return; }
    path(p, "mods\\Apt\\clash\\gamelib\\bg_main.big");
    int r = write_if_changed(p, g_fb, n);
    if (r > 0) { logs("select screen: wrote mods\\Apt\\clash\\gamelib\\bg_main.big ("); logn(tinted / 2u); logs(" character(s) with their own background colour)\r\n"); }
    else if (r < 0) logs("select screen: could not write mods\\Apt\\clash\\gamelib\\bg_main.big\r\n");
}
static uint32_t vox_number(const char* internal);
__attribute__((noinline)) static void select_init(const Entry* e, int count_) {
    uint32_t count = count_ < 0 ? 0u : (uint32_t)count_; if (count > SEL_SLOTS - SEL_NEW) count = SEL_SLOTS - SEL_NEW;
    char p[700]; path(p, "turlin_backup\\select\\main.big");
    if (GetFileAttributesA(p) == 0xFFFFFFFFu) { logs("select screen: no templates in turlin_backup\\select (run the Turlin Engine installer): the menus are left as they are\r\n"); return; }
    for (uint32_t i = 0; i < count; i++) sel_character(e[i].internal, g_sel[i]);
    for (uint32_t i = 0; i < count; i++) { uint32_t v = vox_number(e[i].internal); if (v != ~0u) g_sel[i].voice = v; }
    sel_movie("turlin_backup\\select\\main.big", "mods\\Apt\\clash\\main.big", 0, e, count);
    sel_movie("turlin_backup\\select\\mainBE.big", "mods\\Apt\\clash\\mainBE.big", 0, e, count);
    sel_movie("turlin_backup\\select\\charselect.big", "mods\\Apt\\clash\\screens\\clashCharSelect.big", 1, e, count);
    sel_tiles(e, count);
    sel_portraits(e, count);
    sel_bgtint(count);
    if (count) { logs("select screen: "); logn(count); logs(" added character(s), slots 18-"); logn(SEL_NEW + count - 1); logs("\r\n"); }
    else logs("select screen: no added characters (every added slot is locked)\r\n");
}
// ---- end of the character-select screens ----
// ---- self-contained characters (v47) ----
// A character is its own set of files in mods\characters, and the engine joins them here at every start, before the game opens
// the first shared file (Global.not): nothing a character brings replaces a game file, each piece is added to the game's own
// (the installer keeps those from the player's disc in turlin_backup\stock).
//   <internal>.character   NAME, STATS, ALTSTATS, Z (a zbutton.txt line without the name), LIST (a line for Misc\nvblist.txt),
//                          EFFECTS added base (effect-cache bytes), COLOR and VOICE (select screens, read by select_init),
//                          THROWRETURN (the thrown club comes back off a fighter: throw_return below),
//                          AIRTHROW drop (the super jump attack's club aimed at the nearest fighter: air_aim below)
//   <internal>.not -> Misc\Global.not      <internal>.nfx -> Misc\game.nfx      <internal>.nsa -> turlin.nsa (stage materials)
//   <internal>_hud.xsh -> HUD\hud{ENG,FRA,GER,ITA}.1.xsh      <internal>.gun / .laser / .health / .shield -> characters\*.bin
// The slot order is mods\characters\order.txt: characters already in it keep their place, new ones go after them by name, and
// the file is rewritten. roster.txt and zbutton.txt are built from the pieces (the rest of this file reads those as before).
// Without any such piece nothing is joined: an export from an ImperfectLab older than 1.82 wrote the shared files whole.
uint32_t E_CACHE = 450000u;   // the effect cache (the generated overrides read it): grown when the characters' effects need more
static uint8_t g_fo[1u << 21];
struct Piece { char internal[32], name[32], stats[32], alt[32], z[200]; int hasZ, ret, air; float drop; char list[4][64]; uint32_t nlist, fx_add, fx_base; int blood, altblood; };
// v196: <internal>.blood, up to 16 lines "<effect> <copy> <alternate costume's copy>"
static char g_blc[MAX_NEW][16][3][32]; static int g_blcn[MAX_NEW], g_blc_any = 0, g_blc_logged = 0;
static Piece g_pc[MAX_NEW + 8]; static uint32_t g_npc = 0, g_retn = 0, g_airn = 0;
static int parse_num(const char*& s, float* out);
static const char* JOIN_HEAD = "# built by Turlin Engine from mods\\characters\\*.character at every start - do not edit\r\n";
static void pc_rel(char* rel, const char* internal, const char* tail) { scpy(rel, "mods\\characters\\", 160); sel_cat(rel, internal, 140); sel_cat(rel, tail, 160); }
static int i_less(const char* a, const char* b) { uint32_t k = 0; while (a[k] && up(a[k]) == up(b[k])) k++; return up(a[k]) < up(b[k]); }
__attribute__((noinline)) static int pc_parse(const char* file, Piece& c) {
    char rel[160] = "mods\\characters\\", p[700]; sel_cat(rel, file, 160); path(p, rel);
    uint32_t n = read_file(p, g_fa, 65536); if (n == ~0u) return 0;
    uint32_t L = slen(file); if (L < 11 || L - 10 > 31) return 0;
    for (uint32_t i = 0; i < 32; i++) c.internal[i] = i < L - 10 ? file[i] : 0;
    c.name[0] = c.stats[0] = c.alt[0] = c.z[0] = 0; c.hasZ = c.ret = c.air = 0; c.drop = 0.f; c.nlist = 0; c.fx_add = c.fx_base = 0; c.blood = c.altblood = 0;
    for (uint32_t i = 0; i < n;) {
        uint32_t e = i; while (e < n && g_fa[e] != '\n') e++;
        uint32_t le = e; if (le > i && g_fa[le - 1] == '\r') le--;
        const char* l = (const char*)g_fa + i; char w1[64], w2[64], rest[64]; words(l, le - i, w1, w2, rest);
        if (s_ieq(w1, "NAME")) scpy(c.name, rest, 32);
        else if (s_ieq(w1, "STATS")) scpy(c.stats, w2, 32);
        else if (s_ieq(w1, "ALTSTATS")) scpy(c.alt, w2, 32);
        else if (s_ieq(w1, "LIST")) { if (c.nlist < 4) scpy(c.list[c.nlist++], rest, 64); }
        else if (s_ieq(w1, "BLOOD")) {   // v174: 0 red (default) 1 green 2 orange 3 dark blue 4 dark red 5 none 6 bright green 7 purple; v196: a second number for the alternate costume
            uint32_t b = sel_uint(w2); c.blood = c.altblood = b <= 7u ? (int)b : 0;
            const char* r = rest; while (*r && *r != ' ' && *r != '\t') r++; while (*r == ' ' || *r == '\t') r++;
            if (*r) { b = sel_uint(r); c.altblood = b <= 7u ? (int)b : 0; }
        }
        else if (s_ieq(w1, "THROWRETURN")) c.ret = 1;
        else if (s_ieq(w1, "AIRTHROW")) { const char* r = w2; c.air = parse_num(r, &c.drop); }
        else if (s_ieq(w1, "EFFECTS")) { c.fx_add = sel_uint(w2); const char* r = rest; while (*r && *r != ' ' && *r != '\t') r++; while (*r == ' ' || *r == '\t') r++; c.fx_base = sel_uint(r); }
        else if (s_ieq(w1, "Z")) {   // the whole rest of the line (longer than words() keeps), fields tab separated
            uint32_t a = i; while (a < le && (g_fa[a] == ' ' || g_fa[a] == '\t')) a++; a++;   // past "Z"
            uint32_t k = 0; int gap = 0, any = 0;
            for (; a < le && k < sizeof(c.z) - 2; a++) {
                char ch = (char)g_fa[a];
                if (ch == ' ' || ch == '\t') { gap = 1; continue; }
                if (gap && any) c.z[k++] = '\t';
                gap = 0; any = 1; c.z[k++] = ch;
            }
            c.z[k] = 0; c.hasZ = any;
        }
        i = e + 1;
    }
    return c.name[0] && c.stats[0] && c.alt[0];
}
// a generated file: written when there is something for it, or to clear one an earlier start made
__attribute__((noinline)) static void pc_write(const char* rel, const uint8_t* d, uint32_t n, int wanted, const char* what) {
    char p[700]; path(p, rel);
    if (!wanted && GetFileAttributesA(p) == 0xFFFFFFFFu) return;
    int r = write_if_changed(p, d, n);
    if (r > 0) { logs("characters: wrote "); logs(what); logs("\r\n"); } else if (r < 0) { logs("characters: could not write "); logs(rel); logs("\r\n"); }
}
__attribute__((noinline)) static void pc_text(uint32_t count) {
    uint32_t n = 0, zs = 0; const char* h = JOIN_HEAD;
    auto put = [&](const char* t) { while (*t && n < FBUF - 2) g_fo[n++] = (uint8_t)*t++; };
    put(h);
    for (uint32_t i = 0; i < count; i++) { const Piece& c = g_pc[i]; put(c.internal); put("\t"); put(c.name); put("\t"); put(c.stats); put("\t"); put(c.alt); put("\r\n"); }
    pc_write("mods\\characters\\roster.txt", g_fo, n, 1, "roster.txt");
    n = 0; put(h);
    for (uint32_t i = 0; i < count; i++) if (g_pc[i].hasZ) { put(g_pc[i].internal); put("\t"); put(g_pc[i].z); put("\r\n"); zs++; }
    pc_write("mods\\characters\\zbutton.txt", g_fo, n, zs > 0, "zbutton.txt");
}
__attribute__((noinline)) static void pc_blood(uint32_t count) {
    g_blc_any = 0;
    for (uint32_t c = 0; c < count; c++) {
        g_blcn[c] = 0;
        char rel[160], p[700]; pc_rel(rel, g_pc[c].internal, ".blood"); path(p, rel);
        uint32_t n = read_file(p, g_fa, 65536); if (n == ~0u) continue;
        for (uint32_t i = 0; i < n && g_blcn[c] < 16;) {
            uint32_t e = i; while (e < n && g_fa[e] != '\n') e++;
            uint32_t le = e; if (le > i && g_fa[le - 1] == '\r') le--;
            char w1[64], w2[64], rest[64]; words((const char*)g_fa + i, le - i, w1, w2, rest); i = e + 1;
            const char* r = rest; while (*r && *r != ' ' && *r != '\t') r++; while (*r == ' ' || *r == '\t') r++;
            if (!w1[0] || w1[0] == '#' || !*r || slen(w1) > 31 || slen(w2) > 31 || slen(r) > 31) continue;
            char (*to)[32] = g_blc[c][g_blcn[c]++]; scpy(to[0], w1, 32); scpy(to[1], w2, 32); scpy(to[2], r, 32);
        }
        if (!g_blcn[c]) continue;
        g_blc_any = 1; logs("blood: "); logs(g_pc[c].internal); logs(" has its own copies of "); logn((uint32_t)g_blcn[c]); logs(" blood effects (used without the blood add-on)\r\n");
    }
}
// the roster extension's tables: u32 count, then entries of one size
__attribute__((noinline)) static void pc_table(uint32_t count, const char* tail, const char* dst, uint32_t entry) {
    uint32_t n = 4, c = 0;
    for (uint32_t i = 0; i < count; i++) {
        char rel[160], p[700]; pc_rel(rel, g_pc[i].internal, tail); path(p, rel);
        uint32_t m = read_file(p, g_fa, 65536); if (m == ~0u) continue;
        uint32_t k = m >= 4 ? le32r(g_fa) : 0;
        if (!k || m != 4u + k * entry) { logs("characters: "); logs(rel); logs(" is not a table of this engine's size\r\n"); continue; }
        for (uint32_t j = 4; j < m; j++) g_fo[n++] = g_fa[j];
        c += k;
    }
    le32w(g_fo, c);
    pc_write(dst, g_fo, n, c > 0, dst + 16);
}
// stock + pieces of a text file; pieces are whole files (tail) or the LIST lines (tail 0)
static const char ENGINE_NFX[] =
    "; Turlin Engine effects (v54): the size objects' bursts, after Magneto's megPowerOn\r\npartsys pymGrowFX2\r\nmaterial GE_PAR_starburst_01_BW\r\npart_life 0.25\r\ntype_flags2 0x20882201\r\narea_type 6\r\nmax_particles 12\r\nendcol (255,40,110,255)\r\ntype_flags 0x8081\r\npart_size0 3\r\npart_size1 1.5\r\npartfadeout 0.0\r\npartfadein 0.0\r\nflags 0x60000000\r\nturbulence 0.0\r\ngravity 0.0\r\nspawn_delay 0.0\r\nend\r\n\r\npartsys pymGrowFX0\r\nmaterial GE_PAR_starburst_01_BW\r\npart_life 0.5\r\ntype_flags2 0x20882201\r\narea_type 6\r\nmax_particles 12\r\nendcol (255,40,110,255)\r\ntype_flags 0x8081\r\npart_size0 2\r\npart_size1 0.3\r\npartfadeout 0.1\r\npartfadein 0.0\r\nflags 0x60000000\r\nturbulence 0.0\r\ngravity 0.0\r\nspawn_delay 0.0\r\nend\r\n\r\npartsys pymGrowFX1\r\n"
    "material GE_radialAlpha\r\npart_life 0.5\r\ntype_flags2 0x20882201\r\narea_type 6\r\nmax_particles 12\r\nendcol (255,40,110,255)\r\ntype_flags 0x9\r\npart_size0 2.5\r\npart_size1 0.4\r\nstartcol (255,150,190,255)\r\ntile 0.7\r\npartfadeout 0.1\r\npartfadein 0.0\r\nflags 0x60000000\r\nturbulence 0.0\r\ngravity 0.0\r\nspawn_delay 0.0\r\nend\r\n\r\ncontroller pymGrowFX\r\neffectname pymGrowFX2\r\neffectname pymGrowFX0\r\neffectname pymGrowFX1\r\nend\r\n\r\npartsys pymShrinkFX2\r\nmaterial GE_PAR_starburst_01_BW\r\npart_life 0.25\r\ntype_flags2 0x20882201\r\narea_type 6\r\nmax_particles 12\r\nendcol (255,255,40,30)\r\ntype_flags 0x8081\r\npart_size0 3\r\npart_size1 1.5\r\npartfadeout 0.0\r\npartfadein 0.0\r\nflags 0x60000000\r\nturbulence 0.0\r\ngravity 0.0\r\nspawn_delay 0.0\r\nend\r\n\r\n"
    "partsys pymShrinkFX0\r\nmaterial GE_PAR_starburst_01_BW\r\npart_life 0.5\r\ntype_flags2 0x20882201\r\narea_type 6\r\nmax_particles 12\r\nendcol (255,255,40,30)\r\ntype_flags 0x8081\r\npart_size0 2\r\npart_size1 0.3\r\npartfadeout 0.1\r\npartfadein 0.0\r\nflags 0x60000000\r\nturbulence 0.0\r\ngravity 0.0\r\nspawn_delay 0.0\r\nend\r\n\r\npartsys pymShrinkFX1\r\nmaterial GE_radialAlpha\r\npart_life 0.5\r\ntype_flags2 0x20882201\r\narea_type 6\r\nmax_particles 12\r\nendcol (255,255,40,30)\r\ntype_flags 0x9\r\npart_size0 2.5\r\npart_size1 0.4\r\nstartcol (255,255,170,150)\r\ntile 0.7\r\npartfadeout 0.1\r\npartfadein 0.0\r\nflags 0x60000000\r\nturbulence 0.0\r\ngravity 0.0\r\nspawn_delay 0.0\r\nend\r\n\r\ncontroller pymShrinkFX\r\neffectname pymShrinkFX2\r\neffectname pymShrinkFX0\r\n"
    "effectname pymShrinkFX1\r\nend\r\n\r\n\r\n"
    "partsys pymTunnelFX2\r\nmaterial GE_PAR_starburst_01_BW\r\npart_life 0.35\r\ntype_flags2 0x20882201\r\narea_type 6\r\nmax_particles 12\r\nendcol (255,190,120,255)\r\ntype_flags 0x8081\r\npart_size0 5\r\npart_size1 2.5\r\npartfadeout 0.0\r\npartfadein 0.0\r\nflags 0x60000000\r\nturbulence 0.0\r\ngravity 0.0\r\nspawn_delay 0.0\r\nend\r\n\r\npartsys pymTunnelFX0\r\nmaterial GE_PAR_starburst_01_BW\r\npart_life 0.7\r\ntype_flags2 0x20882201\r\narea_type 6\r\nmax_particles 12\r\nendcol (255,190,120,255)\r\ntype_flags 0x8081\r\npart_size0 3.5\r\npart_size1 0.5\r\npartfadeout 0.1\r\npartfadein 0.0\r\nflags 0x60000000\r\nturbulence 0.0\r\ngravity 0.0\r\nspawn_delay 0.0\r\nend\r\n\r\npartsys pymTunnelFX1\r\nmaterial GE_radialAlpha\r\npart_life 0.7\r\ntype_flags2 0x20882201\r\narea_type 6\r\n"
    "max_particles 12\r\nendcol (255,190,120,255)\r\ntype_flags 0x9\r\npart_size0 4\r\npart_size1 0.6\r\nstartcol (255,255,255,255)\r\ntile 0.7\r\npartfadeout 0.1\r\npartfadein 0.0\r\nflags 0x60000000\r\nturbulence 0.0\r\ngravity 0.0\r\nspawn_delay 0.0\r\nend\r\n\r\n"
    "worldfx pymTunnelFlash\r\nduration 0.9\r\nintensity0 255\r\nradius0 1000\r\nradius1 1000\r\nend\r\n\r\nshockwave pymTunnelWave\r\nstartcol (255,210,160,255)\r\nendcol (255,120,70,255)\r\nmax_particles 30\r\nduration 1.2\r\npart_size0 0\r\npart_size1 0\r\nzoffset 0\r\nradius0 0\r\nradius1 45\r\nwidth0 5\r\nwidth1 5\r\nfadeout 0.7\r\nmaterial GE_bwbGradiantAdd\r\ntype_flags 0x800102\r\nflags 0x400000\r\nrenderradius -1\r\nend\r\n\r\nshockwave pymTunnelWave2\r\nstartcol (255,150,230,255)\r\nendcol (255,60,160,255)\r\nmax_particles 30\r\nduration 0.8\r\npart_size0 0\r\npart_size1 0\r\nzoffset 0\r\nradius0 0\r\nradius1 25\r\nwidth0 2\r\nwidth1 2\r\nfadeout 0.7\r\nmaterial GE_bwbGradiantAdd\r\ntype_flags 0x800102\r\nflags 0x400000\r\nrenderradius -1\r\nend\r\n\r\npartsys pymTunnelGlow\r\n"
    "max_particles 1\r\npart_size0 2\r\npart_size1 30\r\npart_life 1.2\r\ntype_flags2 0x80201\r\ntype_flags 0x9\r\nmaterial GE_radialAlpha\r\nstartcol (255,190,120,255)\r\nendcol (255,255,255,255)\r\nzoffset 1.5\r\nflags 0xa0000000\r\npartfadeout 0.7\r\nduration 0.0\r\nspawn_delay 0.0\r\ngravity 0.0\r\nturbulence 0.0\r\ntile2 0.8\r\nend\r\n\r\ncontroller pymTunnelFX\r\neffectname pymTunnelFlash\r\neffectname pymTunnelWave\r\neffectname pymTunnelWave2\r\neffectname pymTunnelGlow\r\neffectname pymTunnelFX2\r\neffectname pymTunnelFX0\r\neffectname pymTunnelFX1\r\neffectname camShakeMed\r\neffectname rumbleMed\r\nend\r\n\r\n\r\n"
"partsys pymZapA\r\nmaterial GE_PAR_ElectricParticles\r\nmax_particles 14\r\nspawn_delay 0\r\npart_life 0.15\r\npart_size0 2.2\r\npart_size1 3.2\r\narea (2.2,2.2,2.6)\r\nzoffset 2.5\r\nduration 0.3\r\nstartcol (255,220,240,255)\r\nendcol (255,90,170,255)\r\ntype_flags 0x8001\r\ntype_flags2 0x1\r\nflags 0x400000\r\npriority 5\r\nturbulence 0.0\r\ngravity 0.0\r\npartfadein 0.0\r\nend\r\n\r\n"
    "partsys pymZapB\r\nstartcol (255,230,245,255)\r\nendcol (255,60,140,255)\r\nmax_particles 16\r\nspawn_delay 0\r\npart_life 0.6\r\npart_size0 1.5\r\npart_size1 1.5\r\nwidth 0.03\r\npartfadeout 0.4\r\nvelocity (0,6,0)\r\nmaxspread 1\r\ngravity 8\r\nzoffset 2.5\r\nduration 0.3\r\ntype_flags 0x400\r\ntype_flags2 0x1\r\npriority 3\r\nprimitive 4\r\nend\r\n\r\n"
    "controller pymZap\r\neffectname pymZapA\r\neffectname pymZapB\r\nend\r\n\r\ncontroller pymZapGo\r\neffectname pymZapA\r\neffectname pymZapB\r\nsoundid 283\r\nend\r\n\r\n"      // v86: electricity on the time machine from the impact until the warp (pym_zap)
    "controller pymTunnelHold\r\neffectname pymTunnelFlash\r\nend\r\n\r\n"
    "partsys pymFireA\r\nmaterial GE_PAR_FireSprite_04\r\nstartcol (128,128,128,128)\r\nendcol (128,128,128,128)\r\nmax_particles 24\r\nspawn_delay 0.04\r\npart_life 0.6\r\npart_size0 0.9\r\npart_size1 0.3\r\npartfadein 0.4\r\npartfadeout 0.8\r\ngravity 0.0\r\nrotate_speed 60\r\ntype_flags 0x8081\r\ntype_flags2 0x1\r\nturbulence 0.0\r\nrendermax 60\r\nvelocity (0,0,2.2)\r\nmaxspread 0.35\r\nend\r\n\r\npartsys pymFireSmoke\r\nmaterial GE_PAR_smokeSprite\r\nstartcol (90,120,110,100)\r\nmax_particles 8\r\nspawn_delay 0.35\r\npart_life 3.5\r\npart_size0 0.8\r\npart_size1 2.6\r\nrotate_speed 33\r\ntype_flags 0x1008041\r\ntype_flags2 0x1\r\nrendermax 30\r\npartfadeout 0.1\r\nendcol (90,0,0,0)\r\nend\r\n\r\nlight pymFireLight\r\nsize 9\r\nintensity 3\r\nfalloff 0.15\r\nlightstyle 1\r\nstartcol (255,255,140,50)\r\ntype_flags 0x201\r\nflags 0x2000\r\nrenderradius -1\r\nend\r\n\r\nbillboard pymFireHalo\r\nmaterial GE_PAR_lensFlare_01_BW\r\nstartcol (110,255,150,60)\r\nheight 3.5\r\nwidth 1.75\r\nchange_speed 0\r\ntype_flags 0x1\r\nlightstyle 1\r\nend\r\n\r\nproject pymFireProjA\r\nmaterial project_pymfire\r\nsize 9\r\nfov 100\r\nstartcol (255,255,170,90)\r\nspin (90,0,0)\r\ntype_flags 0x73\r\nrotate_speed (0,35,0)\r\nrenderradius 40\r\nend\r\n\r\ncontroller pymFire\r\neffectname pymFireA\r\neffectname pymFireSmoke\r\neffectname pymFireLight\r\neffectname pymFireHalo\r\nsoundid 257\r\nend\r\n\r\ncontroller pymFireProj\r\neffectname pymFireProjA\r\nend\r\n\r\n"      // v96
    // v114 steel fists: the gloves on fire (flames + smoke from both hand markers, a flickering light) and the punch explosion at a hand
    "partsys sfFireA\r\nmaterial GE_PAR_FireSprite_04\r\nstartcol (128,128,128,128)\r\nendcol (128,128,128,128)\r\nmax_particles 30\r\nspawn_delay 0.03\r\npart_life 0.55\r\npart_size0 1.3\r\npart_size1 0.4\r\npartfadein 0.3\r\npartfadeout 0.8\r\ngravity 0.0\r\nrotate_speed 60\r\ntype_flags 0x8081\r\ntype_flags2 0x1\r\nturbulence 0.0\r\nrendermax 60\r\nvelocity (0,0,2.6)\r\nmaxspread 0.45\r\narea (0.35,0.35,0.3)\r\nend\r\n\r\n"
    "partsys sfFireSmoke\r\nmaterial GE_PAR_smokeSprite\r\nstartcol (90,120,110,100)\r\nmax_particles 8\r\nspawn_delay 0.25\r\npart_life 1.6\r\npart_size0 0.6\r\npart_size1 2.0\r\nrotate_speed 33\r\ntype_flags 0x1008041\r\ntype_flags2 0x1\r\nrendermax 30\r\npartfadeout 0.1\r\nendcol (90,0,0,0)\r\nend\r\n\r\n"
    "light sfFireLight\r\nsize 6\r\nintensity 2.5\r\nfalloff 0.15\r\nlightstyle 1\r\nstartcol (255,255,140,50)\r\ntype_flags 0x201\r\nflags 0x2000\r\nrenderradius -1\r\nend\r\n\r\n"
    "partsys sfPunchBoom\r\nmaterial ge_vol_explosion01\r\ntype_flags 0x1008083\r\ntype_flags2 0x8000\r\narea (0.5,0.5,0.4)\r\npart_size0 1.6\r\npart_size1 3.2\r\nrotate_speed 22\r\ncoltype 2\r\nspawn_delay 0.0\r\nduration 0.3\r\nmax_particles 10\r\ngravity -2\r\npartfadeout 0.1\r\nendcol (255,255,255,255)\r\nend\r\n\r\n"
    "controller sfGloveFire\r\neffectname sfFireA\r\nmarkertype 21\r\nmarker_index 1\r\neffectname sfFireA\r\nmarkertype 21\r\nmarker_index 2\r\neffectname sfFireSmoke\r\nmarkertype 21\r\nmarker_index 1\r\neffectname sfFireSmoke\r\nmarkertype 21\r\nmarker_index 2\r\neffectname sfFireLight\r\nmarkertype 21\r\nmarker_index 1\r\nsoundid 257\r\nend\r\n\r\n"
    "controller sfPunchExpR\r\neffectname sfPunchBoom\r\nmarkertype 21\r\nmarker_index 1\r\neffectname sprkLrg\r\nmarkertype 21\r\nmarker_index 1\r\npriority 2\r\nrenderradius 20\r\nsoundid 254\r\nend\r\n\r\n"
    "controller cageBoom\r\neffectname sfPunchBoom\r\neffectname sprkLrg\r\npriority 2\r\nrenderradius 60\r\nsoundid 254\r\nend\r\n\r\n"      // v122: the cage roof hits the mat
    "controller sfPunchExpL\r\neffectname sfPunchBoom\r\nmarkertype 21\r\nmarker_index 2\r\neffectname sprkLrg\r\nmarkertype 21\r\nmarker_index 2\r\npriority 2\r\nrenderradius 20\r\nsoundid 254\r\nend\r\n\r\n"      // v96: stage effect markers (pymfx_fire_<n>, pymfx_fproj_<n>): flames, smoke, a flickering light, a halo; the projected flame light
      // v74: the flash alone, to hold the screen white while the camera catches up

    // v69: the tunnel's words (see pym_words): one still particle each, its material = a texture of the stage (mua_pymtxt*)
    "partsys pymTxtGo\r\nmax_particles 1\r\npart_size0 7\r\npart_size1 7\r\npart_life 2.2\r\ntype_flags2 0x80201\r\ntype_flags 0x9\r\nmaterial mua_pymtxtgo\r\nstartcol (255,255,255,255)\r\nendcol (255,255,255,255)\r\nzoffset 4.6\r\nflags 0xa0000000\r\npartfadeout 0.3\r\nduration 0.0\r\nspawn_delay 0.0\r\ngravity 0.0\r\nturbulence 0.0\r\nend\r\n\r\npartsys pymTxtHome\r\nmax_particles 1\r\npart_size0 7\r\npart_size1 7\r\npart_life 4.0\r\ntype_flags2 0x80201\r\ntype_flags 0x9\r\nmaterial mua_pymtxthome\r\nstartcol (255,255,255,255)\r\nendcol (255,255,255,255)\r\nzoffset 2.8\r\nflags 0xa0000000\r\npartfadeout 0.3\r\nduration 0.0\r\nspawn_delay 2.2\r\ngravity 0.0\r\nturbulence 0.0\r\nend\r\n\r\npartsys pymTxtD1\r\nmax_particles 1\r\npart_size0 7\r\npart_size1 7\r\npart_life 4.0\r\ntype_flags2 0x80201\r\ntype_flags 0x9\r\nmaterial mua_pymtxtd1\r\nstartcol (255,255,255,255)\r\nendcol (255,255,255,255)\r\nzoffset 2.8\r\nflags 0xa0000000\r\npartfadeout 0.3\r\nduration 0.0\r\nspawn_delay 2.2\r\ngravity 0.0\r\nturbulence 0.0\r\nend\r\n\r\npartsys pymTxtD2\r\nmax_particles 1\r\npart_size0 7\r\npart_size1 7\r\npart_life 4.0\r\ntype_flags2 0x80201\r\ntype_flags 0x9\r\nmaterial mua_pymtxtd2\r\nstartcol (255,255,255,255)\r\nendcol (255,255,255,255)\r\nzoffset 2.8\r\nflags 0xa0000000\r\npartfadeout 0.3\r\nduration 0.0\r\nspawn_delay 2.2\r\ngravity 0.0\r\nturbulence 0.0\r\nend\r\n\r\npartsys pymTxtD3\r\nmax_particles 1\r\npart_size0 7\r\npart_size1 7\r\npart_life 4.0\r\ntype_flags2 0x80201\r\ntype_flags 0x9\r\nmaterial mua_pymtxtd3\r\nstartcol (255,255,255,255)\r\nendcol (255,255,255,255)\r\nzoffset 2.8\r\nflags 0xa0000000\r\npartfadeout 0.3\r\nduration 0.0\r\nspawn_delay 2.2\r\ngravity 0.0\r\nturbulence 0.0\r\nend\r\n\r\npartsys pymTxtD4\r\nmax_particles 1\r\npart_size0 7\r\npart_size1 7\r\npart_life 4.0\r\ntype_flags2 0x80201\r\ntype_flags 0x9\r\nmaterial mua_pymtxtd4\r\nstartcol (255,255,255,255)\r\nendcol (255,255,255,255)\r\nzoffset 2.8\r\nflags 0xa0000000\r\npartfadeout 0.3\r\nduration 0.0\r\nspawn_delay 2.2\r\ngravity 0.0\r\nturbulence 0.0\r\nend\r\n\r\ncontroller pymTextHome\r\neffectname pymTxtGo\r\neffectname pymTxtHome\r\nend\r\n\r\ncontroller pymTextD1\r\neffectname pymTxtGo\r\neffectname pymTxtD1\r\nend\r\n\r\ncontroller pymTextD2\r\neffectname pymTxtGo\r\neffectname pymTxtD2\r\nend\r\n\r\ncontroller pymTextD3\r\neffectname pymTxtGo\r\neffectname pymTxtD3\r\nend\r\n\r\ncontroller pymTextD4\r\neffectname pymTxtGo\r\neffectname pymTxtD4\r\nend\r\n\r\n";
// v101: Alex: "Can we add smaller light sources within maps to represent glowing objects or lights? Like the lit floor strips in the
// avengers lab?" Small steady dynamic point lights (the game's 'light' effect, as pymFireLight / stock alarmLight) per kind; the
// ...P kinds use lightstyle 1 (the flicker / pulse the fire light uses). Kinds are text: a marker turlight_<word>_ starts
// controller turLight_<word>, so a new kind is only a new block in mods\turlin_lights.nfx.
// v183b: the newer kinds in their own block, added whether or not mods\turlin_lights.nfx replaces the v101 block (Alex's port has
// that file from 2026-11-19, so v183's candle / dust / haze never existed there); left out only when that file defines turLight_candle.
static const char ENGINE_LIGHTS2[] =
    // v183 (the Church): candle (a flickering warm light and a soft halo over a candelabra's flames), dust (motes drifting in the
    // air of a big room), haze (slow faint smoke banks near the floor). Kinds are lower case: the marker names are read lower-cased.
    "light turLt_candle\r\nsize 6\r\nintensity 2.02\r\nfalloff 0.1\r\nlightstyle 1\r\nstartcol (255,255,165,75)\r\ntype_flags 0x201\r\nflags 0x2000\r\nrenderradius -1\r\nend\r\n\r\n"
    "billboard turCandleHalo\r\nmaterial GE_PAR_lensFlare_01_BW\r\nstartcol (110,255,185,105)\r\nheight 1.3\r\nwidth 1.3\r\nchange_speed 0\r\ntype_flags 0x1\r\nlightstyle 1\r\nend\r\n\r\n"
    "partsys turCandleFire\r\nmaterial GE_PAR_FireSprite_04\r\nstartcol (128,128,128,128)\r\nendcol (128,128,128,128)\r\nmax_particles 10\r\nspawn_delay 0.04\r\npart_life 0.35\r\npart_size0 0.2\r\npart_size1 0.06\r\npartfadein 0.25\r\npartfadeout 0.7\r\ngravity 0.0\r\nrotate_speed 40\r\ntype_flags 0x8081\r\ntype_flags2 0x1\r\nturbulence 0.0\r\nrendermax 80\r\nvelocity (0,0,0.3)\r\nmaxspread 0.06\r\nend\r\n\r\n"
    "controller turLight_wick\r\neffectname turCandleFire\r\nend\r\n\r\n"
    "controller turLight_candle\r\neffectname turLt_candle\r\neffectname turCandleHalo\r\nend\r\n\r\n"
    "partsys turDust\r\nmaterial GE_PAR_lensFlare_01_BW\r\nstartcol (150,255,238,205)\r\nendcol (0,255,238,205)\r\nmax_particles 40\r\nspawn_delay 0.2\r\npart_life 8\r\npart_size0 0.07\r\npart_size1 0.07\r\npartfadein 0.35\r\npartfadeout 0.65\r\ngravity 0.0\r\nrotate_speed 0\r\ntype_flags 0x8081\r\ntype_flags2 0x1\r\nturbulence 0.15\r\nrendermax 80\r\nvelocity (0,0,0.06)\r\nmaxspread 1.0\r\narea (6,6,3)\r\nrenderradius 45\r\nend\r\n\r\n"
    "controller turLight_dust\r\neffectname turDust\r\nend\r\n\r\n"
    "partsys turHaze\r\nmaterial GE_PAR_smokeSprite\r\nstartcol (26,200,205,220)\r\nendcol (0,200,205,220)\r\nmax_particles 6\r\nspawn_delay 3\r\npart_life 18\r\npart_size0 9\r\npart_size1 14\r\npartfadein 0.3\r\npartfadeout 0.4\r\ngravity 0.0\r\nrotate_speed 4\r\ntype_flags 0x1008041\r\ntype_flags2 0x1\r\nturbulence 0.0\r\nrendermax 80\r\nvelocity (0.25,0.15,0.03)\r\nmaxspread 1.0\r\narea (8,8,1.5)\r\nrenderradius -1\r\nend\r\n\r\n"
    "controller turLight_haze\r\neffectname turHaze\r\nend\r\n\r\n"
    ;
static const char ENGINE_LIGHTS[] =
"; Turlin Engine v101 small light sources: controller turLight_<kind> started on every stage object whose model name has turlight_<kind>_ (mods\\turlin_lights.nfx, if it is there, replaces this whole block)\r\n"
    "light turLt_strip\r\nsize 4\r\nintensity 1.6\r\nfalloff 0.15\r\nstartcol (255,255,238,167)\r\ntype_flags 0x201\r\nflags 0x2000\r\nrenderradius -1\r\nend\r\n\r\ncontroller turLight_strip\r\neffectname turLt_strip\r\nend\r\n\r\n"
    "light turLt_stripP\r\nsize 4\r\nintensity 1.6\r\nfalloff 0.15\r\nlightstyle 1\r\nstartcol (255,255,238,167)\r\ntype_flags 0x201\r\nflags 0x2000\r\nrenderradius -1\r\nend\r\n\r\ncontroller turLight_stripP\r\neffectname turLt_stripP\r\nend\r\n\r\n"
    "light turLt_white\r\nsize 4\r\nintensity 1.6\r\nfalloff 0.15\r\nstartcol (255,240,240,255)\r\ntype_flags 0x201\r\nflags 0x2000\r\nrenderradius -1\r\nend\r\n\r\ncontroller turLight_white\r\neffectname turLt_white\r\nend\r\n\r\n"
    "light turLt_whiteP\r\nsize 4\r\nintensity 1.6\r\nfalloff 0.15\r\nlightstyle 1\r\nstartcol (255,240,240,255)\r\ntype_flags 0x201\r\nflags 0x2000\r\nrenderradius -1\r\nend\r\n\r\ncontroller turLight_whiteP\r\neffectname turLt_whiteP\r\nend\r\n\r\n"
    "light turLt_warm\r\nsize 4\r\nintensity 1.6\r\nfalloff 0.15\r\nstartcol (255,255,200,130)\r\ntype_flags 0x201\r\nflags 0x2000\r\nrenderradius -1\r\nend\r\n\r\ncontroller turLight_warm\r\neffectname turLt_warm\r\nend\r\n\r\n"
    "light turLt_warmP\r\nsize 4\r\nintensity 1.6\r\nfalloff 0.15\r\nlightstyle 1\r\nstartcol (255,255,200,130)\r\ntype_flags 0x201\r\nflags 0x2000\r\nrenderradius -1\r\nend\r\n\r\ncontroller turLight_warmP\r\neffectname turLt_warmP\r\nend\r\n\r\n"
    "light turLt_cool\r\nsize 4\r\nintensity 1.6\r\nfalloff 0.15\r\nstartcol (255,190,215,255)\r\ntype_flags 0x201\r\nflags 0x2000\r\nrenderradius -1\r\nend\r\n\r\ncontroller turLight_cool\r\neffectname turLt_cool\r\nend\r\n\r\n"
    "light turLt_coolP\r\nsize 4\r\nintensity 1.6\r\nfalloff 0.15\r\nlightstyle 1\r\nstartcol (255,190,215,255)\r\ntype_flags 0x201\r\nflags 0x2000\r\nrenderradius -1\r\nend\r\n\r\ncontroller turLight_coolP\r\neffectname turLt_coolP\r\nend\r\n\r\n"
    "light turLt_cyan\r\nsize 4\r\nintensity 1.6\r\nfalloff 0.15\r\nstartcol (255,90,230,255)\r\ntype_flags 0x201\r\nflags 0x2000\r\nrenderradius -1\r\nend\r\n\r\ncontroller turLight_cyan\r\neffectname turLt_cyan\r\nend\r\n\r\n"
    "light turLt_cyanP\r\nsize 4\r\nintensity 1.6\r\nfalloff 0.15\r\nlightstyle 1\r\nstartcol (255,90,230,255)\r\ntype_flags 0x201\r\nflags 0x2000\r\nrenderradius -1\r\nend\r\n\r\ncontroller turLight_cyanP\r\neffectname turLt_cyanP\r\nend\r\n\r\n"
    "light turLt_red\r\nsize 4\r\nintensity 1.6\r\nfalloff 0.15\r\nstartcol (255,255,60,50)\r\ntype_flags 0x201\r\nflags 0x2000\r\nrenderradius -1\r\nend\r\n\r\ncontroller turLight_red\r\neffectname turLt_red\r\nend\r\n\r\n"
    "light turLt_redP\r\nsize 4\r\nintensity 1.6\r\nfalloff 0.15\r\nlightstyle 1\r\nstartcol (255,255,60,50)\r\ntype_flags 0x201\r\nflags 0x2000\r\nrenderradius -1\r\nend\r\n\r\ncontroller turLight_redP\r\neffectname turLt_redP\r\nend\r\n\r\n"
    "light turLt_green\r\nsize 4\r\nintensity 1.6\r\nfalloff 0.15\r\nstartcol (255,80,255,110)\r\ntype_flags 0x201\r\nflags 0x2000\r\nrenderradius -1\r\nend\r\n\r\ncontroller turLight_green\r\neffectname turLt_green\r\nend\r\n\r\n"
    "light turLt_greenP\r\nsize 4\r\nintensity 1.6\r\nfalloff 0.15\r\nlightstyle 1\r\nstartcol (255,80,255,110)\r\ntype_flags 0x201\r\nflags 0x2000\r\nrenderradius -1\r\nend\r\n\r\ncontroller turLight_greenP\r\neffectname turLt_greenP\r\nend\r\n\r\n"
    "light turLt_amber\r\nsize 4\r\nintensity 1.6\r\nfalloff 0.15\r\nstartcol (255,255,160,60)\r\ntype_flags 0x201\r\nflags 0x2000\r\nrenderradius -1\r\nend\r\n\r\ncontroller turLight_amber\r\neffectname turLt_amber\r\nend\r\n\r\n"
    "light turLt_amberP\r\nsize 4\r\nintensity 1.6\r\nfalloff 0.15\r\nlightstyle 1\r\nstartcol (255,255,160,60)\r\ntype_flags 0x201\r\nflags 0x2000\r\nrenderradius -1\r\nend\r\n\r\ncontroller turLight_amberP\r\neffectname turLt_amberP\r\nend\r\n\r\n"
    "light turLt_magenta\r\nsize 4\r\nintensity 1.6\r\nfalloff 0.15\r\nstartcol (255,255,80,230)\r\ntype_flags 0x201\r\nflags 0x2000\r\nrenderradius -1\r\nend\r\n\r\ncontroller turLight_magenta\r\neffectname turLt_magenta\r\nend\r\n\r\n"
    "light turLt_magentaP\r\nsize 4\r\nintensity 1.6\r\nfalloff 0.15\r\nlightstyle 1\r\nstartcol (255,255,80,230)\r\ntype_flags 0x201\r\nflags 0x2000\r\nrenderradius -1\r\nend\r\n\r\ncontroller turLight_magentaP\r\neffectname turLt_magentaP\r\nend\r\n\r\n"
    "light turLt_screen\r\nsize 3.5\r\nintensity 1.2\r\nfalloff 0.15\r\nstartcol (255,235,175,115)\r\ntype_flags 0x201\r\nflags 0x2000\r\nrenderradius -1\r\nend\r\n\r\ncontroller turLight_screen\r\neffectname turLt_screen\r\nend\r\n\r\n"
    "light turLt_screenP\r\nsize 3.5\r\nintensity 1.2\r\nfalloff 0.15\r\nlightstyle 1\r\nstartcol (255,235,175,115)\r\ntype_flags 0x201\r\nflags 0x2000\r\nrenderradius -1\r\nend\r\n\r\ncontroller turLight_screenP\r\neffectname turLt_screenP\r\nend\r\n\r\n"
    "light turLt_ring\r\nsize 5\r\nintensity 1.5\r\nfalloff 0.15\r\nstartcol (255,255,150,60)\r\ntype_flags 0x201\r\nflags 0x2000\r\nrenderradius -1\r\nend\r\n\r\ncontroller turLight_ring\r\neffectname turLt_ring\r\nend\r\n\r\n"
    "light turLt_ringP\r\nsize 5\r\nintensity 1.5\r\nfalloff 0.15\r\nlightstyle 1\r\nstartcol (255,255,150,60)\r\ntype_flags 0x201\r\nflags 0x2000\r\nrenderradius -1\r\nend\r\n\r\ncontroller turLight_ringP\r\neffectname turLt_ringP\r\nend\r\n\r\n"
    ;

// ---- v174: MK9 blood, the effects (mods\turlin_blood.nfx) ----
// Every block in that file (any type) replaces the game's block of the same name in Misc\game.nfx; the file is then added whole.
static uint8_t g_blf[1u << 19]; static uint32_t g_bln = 0, g_blnames = 0, g_blrep = 0; static int g_bl = 0;
static uint32_t g_blno[2048]; static uint8_t g_blnl[2048];
static int bl_word_start(const uint8_t* d, uint32_t i, uint32_t e, uint32_t* ns, uint32_t* nl) {   // a block's first line: "<type> <name>"
    if (i >= e || d[i] == ' ' || d[i] == '\t' || d[i] == ';' || d[i] == '\r' || d[i] == '\n') return 0;
    uint32_t k = i; while (k < e && d[k] != ' ' && d[k] != '\t') k++;
    while (k < e && (d[k] == ' ' || d[k] == '\t')) k++;
    uint32_t a = k; while (k < e && d[k] != ' ' && d[k] != '\t' && d[k] != '\r') k++;
    if (k == a || k - a > 63) return 0;
    *ns = a; *nl = k - a; return 1;
}
static int bl_is_end(const uint8_t* d, uint32_t i, uint32_t e) {
    while (i < e && (d[i] == ' ' || d[i] == '\t')) i++;
    return e - i >= 3 && d[i] == 'e' && d[i + 1] == 'n' && d[i + 2] == 'd' && (e - i == 3 || d[i + 3] == '\r' || d[i + 3] == ' ' || d[i + 3] == '\t');
}
__attribute__((noinline)) static uint32_t bl_filter(uint32_t n) {
    char p[700]; path(p, "mods\\turlin_blood.nfx");
    uint32_t m = read_file(p, g_blf, sizeof(g_blf) - 4); g_bl = 0; g_blnames = g_blrep = 0;
    if (m == ~0u || m < 16) { logs("blood: no mods\\turlin_blood.nfx (the blood add-on) - the game's own blood\r\n"); return n; }
    g_bln = m; g_bl = 1;
    int in = 0;
    for (uint32_t i = 0; i < m;) {          // the names it defines
        uint32_t e = i; while (e < m && g_blf[e] != '\n') e++;
        uint32_t ns, nl;
        if (!in) { if (bl_word_start(g_blf, i, e, &ns, &nl)) { if (g_blnames < 2048) { g_blno[g_blnames] = ns; g_blnl[g_blnames] = (uint8_t)nl; g_blnames++; } in = 1; } }
        else if (bl_is_end(g_blf, i, e)) in = 0;
        i = e + 1;
    }
    uint32_t w = 0; in = 0; int drop = 0;
    for (uint32_t i = 0; i < n;) {          // the game's file, without the blocks named there
        uint32_t e = i; while (e < n && g_fo[e] != '\n') e++;
        uint32_t ns, nl, le = e < n ? e + 1 : e;
        if (!in && bl_word_start(g_fo, i, e, &ns, &nl)) {
            in = 1; drop = 0;
            for (uint32_t k = 0; k < g_blnames && !drop; k++) {
                if (g_blnl[k] != nl) continue;
                uint32_t j = 0; while (j < nl && g_fo[ns + j] == g_blf[g_blno[k] + j]) j++;
                drop = j == nl;
            }
            if (drop) g_blrep++;
        }
        if (!drop) for (uint32_t k = i; k < le; k++) g_fo[w++] = g_fo[k];
        if (in && bl_is_end(g_fo, i, e)) { in = 0; drop = 0; }
        i = le;
    }
    return w;
}
__attribute__((noinline)) static void pc_append(uint32_t count, const char* stock, const char* tail, const char* dst, const char* what) {
    char p[700]; path(p, stock);
    uint32_t n = read_file(p, g_fo, FBUF / 2), any = 0;
    if (n == ~0u) { logs("characters: no "); logs(stock); logs(" (run the Turlin Engine installer): "); logs(what); logs(" not joined\r\n"); return; }
    if (tail && tail[1] == 'n' && tail[2] == 'f') n = bl_filter(n);      // v174: the game's blocks that mods\turlin_blood.nfx replaces are left out
    if (n && g_fo[n - 1] != '\n') { g_fo[n++] = '\r'; g_fo[n++] = '\n'; }
    for (uint32_t i = 0; i < count; i++) {
        if (!tail) { for (uint32_t k = 0; k < g_pc[i].nlist; k++) { const char* t = g_pc[i].list[k]; while (*t && n < FBUF - 2) g_fo[n++] = (uint8_t)*t++; g_fo[n++] = '\r'; g_fo[n++] = '\n'; any++; } continue; }
        char rel[160]; pc_rel(rel, g_pc[i].internal, tail); path(p, rel);
        uint32_t m = read_file(p, g_fa, FBUF / 2); if (m == ~0u) continue;
        if (n + m + 4 > FBUF) { logs("characters: "); logs(what); logs(" is full: "); logs(rel); logs(" left out\r\n"); continue; }
        for (uint32_t k = 0; k < m; k++) g_fo[n++] = g_fa[k];
        if (m && g_fa[m - 1] != '\n') { g_fo[n++] = '\r'; g_fo[n++] = '\n'; }
        any++;
    }
    char q[700]; path(q, "mods\\turlin_no_engine_effects.txt");
    if (tail && tail[1] == 'n' && tail[2] == 'f' && GetFileAttributesA(q) == 0xFFFFFFFFu) {      // v54: the engine's own effects go into game.nfx too (that file in mods = leave them out)
        const char* t = ENGINE_NFX; while (*t && n < FBUF - 2) g_fo[n++] = (uint8_t)*t++; any++;
        char lp[700]; path(lp, "mods\\turlin_lights.nfx");      // v101: the small lights (that file in mods = its blocks instead of the built-in ones)
        uint32_t lm = read_file(lp, g_fa, FBUF / 4);
        if (lm != ~0u && n + lm + 4 < FBUF) { for (uint32_t k = 0; k < lm; k++) g_fo[n++] = g_fa[k]; g_fo[n++] = '\r'; g_fo[n++] = '\n'; logs("characters: small lights from mods\\turlin_lights.nfx\r\n"); }
        else { const char* u = ENGINE_LIGHTS; while (*u && n < FBUF - 2) g_fo[n++] = (uint8_t)*u++; }
        bool has_candle = false;
        if (lm != ~0u) { const char* kc = "turLight_candle"; for (uint32_t k = 0; k + 15 <= lm && !has_candle; k++) { uint32_t j = 0; while (kc[j] && g_fa[k + j] == (uint8_t)kc[j]) j++; if (!kc[j]) has_candle = true; } }
        if (!has_candle) { const char* u = ENGINE_LIGHTS2; while (*u && n < FBUF - 2) g_fo[n++] = (uint8_t)*u++; logs("characters: small light kinds candle, dust, haze added\r\n"); }
    }
    if (tail && tail[1] == 'n' && tail[2] == 'f' && g_bl && n + g_bln + 4 < FBUF) {   // v174: the MK9 blood effects
        for (uint32_t k = 0; k < g_bln; k++) g_fo[n++] = g_blf[k];
        g_fo[n++] = '\r'; g_fo[n++] = '\n'; any++;
        logs("blood: mods\\turlin_blood.nfx joined ("); logn(g_blnames); logs(" blocks, "); logn(g_blrep); logs(" of the game's replaced)\r\n");
    }
    pc_write(dst, g_fo, n, any > 0, what);
}
// Global.not: "NOT\x10", u32 1, u32 count, index {name[0x20], u32 body offset}, bodies in index order to the end of the file
__attribute__((noinline)) static void pc_templates(uint32_t count) {
    char p[700]; path(p, "turlin_backup\\stock\\Global.not");
    uint32_t sn = read_file(p, g_fb, FBUF);
    if (sn == ~0u || sn < 12 || g_fb[0] != 'N' || g_fb[1] != 'O' || g_fb[2] != 'T') { logs("characters: no turlin_backup\\stock\\Global.not (run the Turlin Engine installer): templates not joined\r\n"); return; }
    uint32_t N = le32r(g_fb + 8), sb = 12u + N * 0x24u;
    if (sb > sn) return;
    // the pieces, one after another in g_fa; each new template: where its name and body are
    static uint32_t tn[1024], tb[1024], tl[1024]; uint32_t T = 0, fa = 0, body = 0;
    for (uint32_t i = 0; i < count; i++) {
        char rel[160]; pc_rel(rel, g_pc[i].internal, ".not"); path(p, rel);
        uint32_t m = read_file(p, g_fa + fa, FBUF - fa); if (m == ~0u) continue;
        const uint8_t* d = g_fa + fa;
        uint32_t k = m >= 12 && d[0] == 'N' && d[1] == 'O' && d[2] == 'T' ? le32r(d + 8) : ~0u;
        if (k == ~0u || 12u + k * 0x24u > m) { logs("characters: "); logs(rel); logs(" is not a template file\r\n"); continue; }
        for (uint32_t j = 0; j < k && T < 1024; j++) {
            const uint8_t* e = d + 12 + j * 0x24; uint32_t off = le32r(e + 0x20), end = j + 1 < k ? le32r(e + 0x44) : m;
            if (off > end || end > m) { logs("characters: "); logs(rel); logs(" is damaged\r\n"); break; }
            int dup = 0;
            for (uint32_t q = 0; q < N && !dup; q++) dup = s_ieq((const char*)g_fb + 12 + q * 0x24, (const char*)e);
            for (uint32_t q = 0; q < T && !dup; q++) dup = s_ieq((const char*)g_fa + tn[q], (const char*)e);
            if (dup) { logs("characters: template "); logs((const char*)e); logs(" is there already: the second one is left out\r\n"); continue; }
            tn[T] = fa + 12 + j * 0x24; tb[T] = fa + off; tl[T] = end - off; body += end - off; T++;
        }
        fa += (m + 3u) & ~3u;
        if (fa + 65536 > FBUF) break;
    }
    uint32_t shift = T * 0x24u, total = sn + shift + body;
    if (total > FBUF) { logs("characters: the templates do not fit\r\n"); return; }
    for (uint32_t k = 0; k < 8; k++) g_fo[k] = g_fb[k];
    le32w(g_fo + 8, N + T);
    uint32_t w = 12;
    for (uint32_t q = 0; q < N; q++) { for (uint32_t k = 0; k < 0x20; k++) g_fo[w + k] = g_fb[12 + q * 0x24 + k]; le32w(g_fo + w + 0x20, le32r(g_fb + 12 + q * 0x24 + 0x20) + shift); w += 0x24; }
    uint32_t at = sn + shift;
    for (uint32_t q = 0; q < T; q++) { for (uint32_t k = 0; k < 0x20; k++) g_fo[w + k] = g_fa[tn[q] + k]; le32w(g_fo + w + 0x20, at); at += tl[q]; w += 0x24; }
    for (uint32_t k = sb; k < sn; k++) g_fo[w++] = g_fb[k];
    for (uint32_t q = 0; q < T; q++) for (uint32_t k = 0; k < tl[q]; k++) g_fo[w++] = g_fa[tb[q] + k];
    // v52: debris stays. The broken-off pieces of props (template prp_propbust, and the Bugle letters' scaffold) are removed
    // 10 s after they spawn (property 4 = 10000 ms); 0 = never, as the game's own column and concrete pieces have it. The quick
    // ones (prp_propbust_fastfade 2 s, prp_propbust_glass) are left as they are. Off with a file mods\turlin_debris_fades.txt.
    int kept = 0;
    { char sw[700]; path(sw, "mods\\turlin_debris_fades.txt");
      if (GetFileAttributesA(sw) == 0xFFFFFFFFu)
        for (uint32_t q = 0; q < N + T; q++) {
            const char* en = (const char*)g_fo + 12 + q * 0x24;
            if (!s_ieq(en, "prp_propbust") && !s_ieq(en, "prp_propbust_DBletterScaffold")) continue;
            uint32_t off = le32r(g_fo + 12 + q * 0x24 + 0x20); if (off + 4 > w) continue;
            uint32_t k = le32r(g_fo + off);
            for (uint32_t j = 0; j < k && off + 4 + (j + 1) * 36 <= w; j++)
                if (le32r(g_fo + off + 4 + j * 36) == 4u && le32r(g_fo + off + 8 + j * 36) == 10000u) { le32w(g_fo + off + 8 + j * 36, 0u); kept++; }
        }
    }
    if (kept) logs("debris: broken-off pieces stay (they no longer vanish after 10 s)\r\n");
    pc_write("mods\\Misc\\Global.not", g_fo, w, T > 0 || kept > 0, "Global.not");
    if (T) { logs("characters: "); logn(T); logs(" template(s) joined\r\n"); }
}
// An image bank (.xsh): magic, u32 LE size, BE count, BE header size, entries {BE offset, BE size, name\0}, tag bytes to the header
// size, then the records, each placed so that its offset + 0x20 is 0x80-aligned ("Buy ERTS" starts every gap).
__attribute__((noinline)) static void pc_hud(uint32_t count, const char* lang) {
    char srel[80] = "turlin_backup\\stock\\hud", drel[80] = "mods\\HUD\\hud", p[700];
    sel_cat(srel, lang, 80); sel_cat(srel, ".1.xsh", 80); sel_cat(drel, lang, 80); sel_cat(drel, ".1.xsh", 80);
    path(p, srel);
    uint32_t sn = read_file(p, g_fb, FBUF);
    if (sn == ~0u || sn < 16) { logs("characters: no "); logs(srel); logs(" (run the Turlin Engine installer): HUD pictures not joined\r\n"); return; }
    static uint32_t rn[512], ro[512], rs[512]; static uint8_t* rb[512]; uint32_t R = 0, fa = 0, S = be32r(g_fb + 8), q = 16, added = 0;
    for (uint32_t i = 0; i < S && R < 512 && q + 9 < sn; i++) { rb[R] = g_fb; ro[R] = be32r(g_fb + q); rs[R] = be32r(g_fb + q + 4); rn[R] = q + 8; uint32_t e = q + 8; while (e < sn && g_fb[e]) e++; q = e + 1; R++; }
    uint32_t head0 = be32r(g_fb + 12), tag = q, tagLen = head0 > q ? head0 - q : 0;
    for (uint32_t i = 0; i < count; i++) {
        char rel[160]; pc_rel(rel, g_pc[i].internal, "_hud.xsh"); path(p, rel);
        uint32_t m = read_file(p, g_fa + fa, FBUF - fa); if (m == ~0u) continue;
        uint8_t* d = g_fa + fa; uint32_t k = m >= 16 ? be32r(d + 8) : 0, o = 16;
        for (uint32_t j = 0; j < k && R < 512 && o + 9 < m; j++) {
            uint32_t off = be32r(d + o), sz = be32r(d + o + 4), e = o + 8; while (e < m && d[e]) e++;
            int dup = 0; for (uint32_t x = 0; x < R && !dup; x++) dup = s_ieq((const char*)rb[x] + rn[x], (const char*)d + o + 8);
            if (!dup && off + sz <= m) { rb[R] = d; ro[R] = off; rs[R] = sz; rn[R] = o + 8; R++; added++; }
            o = e + 1;
        }
        fa += (m + 3u) & ~3u;
        if (fa + 65536 > FBUF) break;
    }
    uint32_t head = 16 + tagLen; for (uint32_t x = 0; x < R; x++) head += 8 + slen((const char*)rb[x] + rn[x]) + 1;
    static uint32_t at[512]; uint32_t pos = head;
    for (uint32_t x = 0; x < R; x++) { pos = ((pos + 0x20u + 0x7Fu) & ~0x7Fu) - 0x20u; at[x] = pos; pos += rs[x]; }
    uint32_t total = (sn % 0x20u) == 0 ? (pos + 0x1Fu) & ~0x1Fu : pos;
    if (total > FBUF) { logs("characters: the HUD pictures do not fit\r\n"); return; }
    for (uint32_t k = 0; k < total; k++) g_fo[k] = 0;
    for (uint32_t k = 0; k < 4; k++) g_fo[k] = g_fb[k];
    le32w(g_fo + 4, total); be32w(g_fo + 8, R); be32w(g_fo + 12, head);
    uint32_t w = 16;
    for (uint32_t x = 0; x < R; x++) { be32w(g_fo + w, at[x]); be32w(g_fo + w + 4, rs[x]); w += 8; const char* nm = (const char*)rb[x] + rn[x]; while (*nm) g_fo[w++] = (uint8_t)*nm++; g_fo[w++] = 0; }
    for (uint32_t k = 0; k < tagLen; k++) g_fo[w++] = g_fb[tag + k];
    static const char pad[9] = "Buy ERTS";
    for (uint32_t x = 0; x < R; x++) {
        for (uint32_t k = 0; k < 8 && w + k < at[x]; k++) g_fo[w + k] = (uint8_t)pad[k];
        for (uint32_t k = 0; k < rs[x]; k++) g_fo[at[x] + k] = rb[x][ro[x] + k];
        w = at[x] + rs[x];
    }
    pc_write(drel, g_fo, total, added > 0, drel + 9);
}
// ---- a stage's own HUD overlay pictures (v140) ----
// mods\Stages\<stage file stem>_overlayENG.xsh (PymLab.stage -> PymLab_overlayENG.xsh): an .xsh whose records go into the game's
// hudENG.2.xsh, the file with the full-screen overlay pages. A record with a name the game's file has REPLACES that one; a new one
// goes in before the first "overlay..." page (the pages stay last, as the game has them). The result is mods\HUD\hudENG.2.xsh,
// rebuilt at every start from turlin_backup\stock\hudENG.2.xsh, so a stage copied into mods has its pictures on the next start and
// a removed one takes them with it. mods\HUD\turlin_overlays.txt marks the file as the engine's: a hudENG.2.xsh somebody else
// put there (and which differs from what the engine would write) is left alone. English only - the other languages' pages differ.
__attribute__((noinline)) static void stage_overlays() {
    static const char SREL[] = "turlin_backup\\stock\\hudENG.2.xsh";
    char p[700], dp[700], mp[700]; path(dp, "mods\\HUD\\hudENG.2.xsh"); path(mp, "mods\\HUD\\turlin_overlays.txt");
    int ours = GetFileAttributesA(mp) != 0xFFFFFFFFu, there = GetFileAttributesA(dp) != 0xFFFFFFFFu;
    static uint8_t* pd[S_ADD]; static uint32_t pn[S_ADD], pk[S_ADD]; uint32_t np = 0, fa = 0;
    for (uint32_t k = 0; k < g_stn && np < S_ADD; k++) {
        char rel[200] = "mods\\Stages\\"; uint32_t q = slen(rel), dot = 0;
        for (uint32_t i = 0; g_st[k].file[i]; i++) if (g_st[k].file[i] == '.') dot = i;
        for (uint32_t i = 0; i < dot && q < 150; i++) rel[q++] = g_st[k].file[i];
        rel[q] = 0; sel_cat(rel, "_overlayENG.xsh", 200);
        path(p, rel);
        if (GetFileAttributesA(p) == 0xFFFFFFFFu) continue;
        uint32_t m = fa + 64 < FBUF ? read_file(p, g_fa + fa, FBUF - fa) : ~0u;
        if (m == ~0u || m < 16) { logs("stage overlays: "); logs(rel); logs(" could not be read (the pieces together are over 2 MB?): skipped\r\n"); continue; }
        pd[np] = g_fa + fa; pn[np] = m; pk[np] = k; np++; fa += (m + 3u) & ~3u;
    }
    if (!np && !(ours && there)) return;
    path(p, SREL);
    uint32_t sn = read_file(p, g_fb, FBUF);
    int stock = sn != ~0u && sn >= 16;
    static uint32_t rn[512], ro[512], rs[512]; static uint8_t *rb[512], *nb[512]; static int8_t rw[512];   // name at nb+rn, data at rb+ro
    uint32_t R = 0, S = stock ? be32r(g_fb + 8) : 0, q = 16, added = 0, repl = 0;
    for (uint32_t i = 0; i < S && R < 512 && q + 9 < sn; i++) {
        nb[R] = rb[R] = g_fb; ro[R] = be32r(g_fb + q); rs[R] = be32r(g_fb + q + 4); rn[R] = q + 8; rw[R] = -1;
        if (ro[R] > sn || rs[R] > sn - ro[R]) stock = 0;
        uint32_t e = q + 8; while (e < sn && g_fb[e]) e++; q = e + 1; R++;
    }
    if (stock && (R != S || !R)) stock = 0;
    if (!stock) { logs("stage overlays: no good "); logs(SREL); logs(np ? " (run the Turlin Engine installer): the added stages' HUD overlay pictures are not in the game\r\n" : " (run the Turlin Engine installer): mods\\HUD\\hudENG.2.xsh still has a removed stage's pictures\r\n"); return; }
    if (!np) {      // the engine made the file for a stage that is gone: the game's own again
        int r = write_if_changed(dp, g_fb, sn);
        logs(r > 0 ? "stage overlays: no stage brings HUD overlay pictures now - mods\\HUD\\hudENG.2.xsh is the game's own again\r\n" : r < 0 ? "stage overlays: could not write mods\\HUD\\hudENG.2.xsh\r\n" : "");
        return;
    }
    uint32_t head0 = be32r(g_fb + 12), tag = q, tagLen = head0 > q ? head0 - q : 0;
    auto page = [](const char* t) { static const char O[] = "OVERLAY"; for (int i = 0; i < 7; i++) if (up(t[i]) != O[i]) return false; return true; };
    for (uint32_t i = 0; i < np; i++) {
        uint8_t* d = pd[i]; uint32_t m = pn[i], k = be32r(d + 8), o = 16, took = 0;
        if (d[0] != g_fb[0] || d[1] != g_fb[1] || d[2] != g_fb[2] || d[3] != g_fb[3]) k = 0;      // not this game's kind of .xsh
        for (uint32_t j = 0; j < k && o + 9 < m; j++) {
            uint32_t off = be32r(d + o), sz = be32r(d + o + 4), e = o + 8; while (e < m && d[e]) e++;
            const char* nm = (const char*)d + o + 8;
            if (e < m && sz && off <= m && sz <= m - off) {
                uint32_t x = 0; while (x < R && !s_ieq((const char*)nb[x] + rn[x], nm)) x++;
                if (x < R) {
                    if (rw[x] >= 0) { logs("stage overlays: "); logs(nm); logs(" comes from more than one stage - the one of "); logs(g_st[pk[i]].file); logs(" is used\r\n"); }
                    else repl++;
                    rb[x] = d; ro[x] = off; rs[x] = sz; rw[x] = (int8_t)i; took++;
                } else if (R < 512) {
                    uint32_t at = 0; while (at < R && !page((const char*)nb[at] + rn[at])) at++;
                    for (uint32_t y = R; y > at; y--) { nb[y] = nb[y - 1]; rb[y] = rb[y - 1]; rn[y] = rn[y - 1]; ro[y] = ro[y - 1]; rs[y] = rs[y - 1]; rw[y] = rw[y - 1]; }
                    nb[at] = rb[at] = d; rn[at] = o + 8; ro[at] = off; rs[at] = sz; rw[at] = (int8_t)i; R++; added++; took++;
                }
            }
            o = e + 1;
        }
        logs("stage overlays: "); logs(g_st[pk[i]].file); logs(" brings "); if (took) logn(took); logs(!took ? "no usable HUD overlay pictures (its _overlayENG.xsh is not this game's kind of picture file, or is cut short)\r\n" : took == 1 ? " HUD overlay picture\r\n" : " HUD overlay pictures\r\n");
    }
    uint32_t head = 16 + tagLen; for (uint32_t x = 0; x < R; x++) head += 8 + slen((const char*)nb[x] + rn[x]) + 1;
    static uint32_t at[512]; uint32_t pos = head;
    for (uint32_t x = 0; x < R; x++) { pos = ((pos + 0x20u + 0x7Fu) & ~0x7Fu) - 0x20u; at[x] = pos; pos += rs[x]; }
    uint32_t total = (sn % 0x20u) == 0 ? (pos + 0x1Fu) & ~0x1Fu : pos;
    if (total > FBUF) { logs("stage overlays: the pictures do not fit (the joined file would be over 2 MB) - none added\r\n"); return; }
    for (uint32_t k = 0; k < total; k++) g_fo[k] = 0;
    for (uint32_t k = 0; k < 4; k++) g_fo[k] = g_fb[k];
    le32w(g_fo + 4, total); be32w(g_fo + 8, R); be32w(g_fo + 12, head);
    uint32_t w = 16;
    for (uint32_t x = 0; x < R; x++) { be32w(g_fo + w, at[x]); be32w(g_fo + w + 4, rs[x]); w += 8; const char* nm = (const char*)nb[x] + rn[x]; while (*nm) g_fo[w++] = (uint8_t)*nm++; g_fo[w++] = 0; }
    for (uint32_t k = 0; k < tagLen; k++) g_fo[w++] = g_fb[tag + k];
    static const char pad[9] = "Buy ERTS";
    for (uint32_t x = 0; x < R; x++) {
        for (uint32_t k = 0; k < 8 && w + k < at[x]; k++) g_fo[w + k] = (uint8_t)pad[k];
        for (uint32_t k = 0; k < rs[x]; k++) g_fo[at[x] + k] = rb[x][ro[x] + k];
        w = at[x] + rs[x];
    }
    if (there && !ours) {      // a file that was put there by hand: only taken over when it is what the engine would write
        uint32_t cn = read_file(dp, g_fc, FBUF); int same = cn == total;
        for (uint32_t k = 0; same && k < total; k++) same = g_fc[k] == g_fo[k];
        if (!same) { logs("stage overlays: mods\\HUD\\hudENG.2.xsh is there already and is not the engine's - left alone, so the added stages' HUD overlay pictures may be missing (delete it and start the game again to let the engine make it)\r\n"); return; }
    }
    int r = write_if_changed(dp, g_fo, total);
    if (r < 0) { logs("stage overlays: could not write mods\\HUD\\hudENG.2.xsh\r\n"); return; }
    static const char MK[] = "# built by Turlin Engine. mods\\HUD\\hudENG.2.xsh is the game's own file plus the HUD overlay pictures of the added stages\r\n# (mods\\Stages\\*_overlayENG.xsh). It is rebuilt every time the game starts - do not edit it.\r\n";
    write_if_changed(mp, (const uint8_t*)MK, sizeof(MK) - 1u);
    logs(r > 0 ? "stage overlays: wrote mods\\HUD\\hudENG.2.xsh (" : "stage overlays: mods\\HUD\\hudENG.2.xsh is up to date ("); logn(added); logs(" added, "); logn(repl); logs(" replaced, "); logn(total); logs(" bytes)\r\n");
}
static int g_booted = 0;
__attribute__((noinline)) static void chars_join() {
    // 1. the pieces
    char p[700]; path(p, "mods\\characters\\*.character");
    static uint8_t fd[600]; static char names[MAX_NEW + 8][64]; uint32_t nn = 0;
    void* h = FindFirstFileA(p, fd);
    if (h != (void*)~(uintptr_t)0) {
        do { if (!(fd[0] & 0x10) && nn < MAX_NEW + 8) scpy(names[nn++], (const char*)fd + 44, 64); } while (FindNextFileA(h, fd));
        FindClose(h);
    }
    static Piece all[MAX_NEW + 8]; uint32_t na = 0;
    for (uint32_t i = 0; i < nn; i++) if (pc_parse(names[i], all[na])) na++;
    for (uint32_t i = 1; i < na; i++) for (uint32_t j = i; j > 0 && i_less(all[j].internal, all[j - 1].internal); j--) { Piece t = all[j]; all[j] = all[j - 1]; all[j - 1] = t; }
    // an engine-built roster.txt (or none) means the shared files are ours to rebuild even with no pieces left
    path(p, "mods\\characters\\roster.txt");
    uint32_t rn = read_file(p, g_fa, 65536); int ours = rn != ~0u && rn >= 24 && g_fa[2] == 'b' && g_fa[3] == 'u' && g_fa[4] == 'i' && g_fa[5] == 'l' && g_fa[6] == 't';
    if (!na && !ours) return;
    // 2. the order: order.txt first, then the new ones by name
    static uint8_t used[MAX_NEW + 8]; for (uint32_t i = 0; i < MAX_NEW + 8; i++) used[i] = 0;
    g_npc = 0;
    path(p, "mods\\characters\\order.txt");
    uint32_t on = read_file(p, g_fa, 65536);
    for (uint32_t i = 0; on != ~0u && i < on;) {
        uint32_t e = i; while (e < on && g_fa[e] != '\n') e++;
        uint32_t le = e; if (le > i && g_fa[le - 1] == '\r') le--;
        char w1[64], w2[64], rest[64]; words((const char*)g_fa + i, le - i, w1, w2, rest);
        if (w1[0] && w1[0] != '#') for (uint32_t k = 0; k < na; k++) if (!used[k] && s_ieq(all[k].internal, w1) && g_npc < (uint32_t)MAX_NEW) { g_pc[g_npc++] = all[k]; used[k] = 1; }
        i = e + 1;
    }
    for (uint32_t k = 0; k < na; k++) if (!used[k]) { if (g_npc < (uint32_t)MAX_NEW) g_pc[g_npc++] = all[k]; else { logs("characters: no slot left for "); logs(all[k].internal); logs("\r\n"); } }
    { uint32_t n = 0; const char* t = "# the order of the added characters on the select screen (Turlin Engine keeps it; new characters go at the end)\r\n";
      while (*t) g_fo[n++] = (uint8_t)*t++;
      for (uint32_t i = 0; i < g_npc; i++) { t = g_pc[i].internal; while (*t) g_fo[n++] = (uint8_t)*t++; g_fo[n++] = '\r'; g_fo[n++] = '\n'; }
      pc_write("mods\\characters\\order.txt", g_fo, n, g_npc > 0, "order.txt"); }
    // 3. the joined files
    pc_text(g_npc);
    pc_table(g_npc, ".gun", "mods\\characters\\gun.bin", 0x120u);
    pc_table(g_npc, ".laser", "mods\\characters\\laser.bin", 0xA0u);
    pc_table(g_npc, ".health", "mods\\characters\\health.bin", 0x50u);
    pc_table(g_npc, ".shield", "mods\\characters\\shield.bin", 0xDCu);
    pc_blood(g_npc);
    pc_templates(g_npc);
    pc_append(g_npc, "turlin_backup\\stock\\game.nfx", ".nfx", "mods\\Misc\\game.nfx", "game.nfx");
    pc_append(g_npc, "turlin_backup\\stock\\nvblist.txt", 0, "mods\\Misc\\nvblist.txt", "nvblist.txt");
    static const char* LANG[4] = { "ENG", "FRA", "GER", "ITA" };
    for (int k = 0; k < 4; k++) pc_hud(g_npc, LANG[k]);
    // 4. the effect cache
    uint32_t base_use = 0, add = 0;
    for (uint32_t i = 0; i < g_npc; i++) { add += g_pc[i].fx_add; if (g_pc[i].fx_base > base_use) base_use = g_pc[i].fx_base; }
    uint32_t need = ((add ? base_use + add + 0x800u : 450000u) + 0x8000u + (g_bl ? 0x40000u : 0u) + 0x3FFu) & ~0x3FFu;      // v54: + 32 KB for the engine's own effects; v174: + 256 KB for the blood effects
    if (need > E_CACHE) { E_CACHE = need; logs("characters: effect cache "); logn(E_CACHE); logs(" bytes\r\n"); }
    g_retn = g_airn = 0;
    for (uint32_t i = 0; i < g_npc; i++) {
        if (g_pc[i].ret) { g_retn++; logs("characters: "); logs(g_pc[i].internal); logs("'s thrown club comes back off fighters\r\n"); }
        if (g_pc[i].air) { g_airn++; logs("characters: "); logs(g_pc[i].internal); logs("'s air throw aims at the nearest fighter\r\n"); }
    }
    logs("characters: "); logn(g_npc); logs(" self-contained character(s) joined\r\n");
}
// the first thing the engine does: once, before the game opens Global.not (called from every early hook)
extern "C" void turlin_boot() {
    if (g_booted) return;
    g_booted = 1;
    dir_init();
    chars_join();
}
// v201: a character's own selection sound, mods\characters\<internal>_voice.ima: 'VOC1', u32 samples, u32 rate, mono Xbox IMA blocks
// (36 bytes per 64 samples). The installer's template of the menus' bank (turlin_backup\select\SFX_FE.abk, menus/voices.ts) plays
// numbers 48..74, one per added slot: here each sound becomes the slot's sample (60 + slot), and the bank goes to mods\Sounds.
// The sound system opens this bank before Global.not, so it is made when the game asks for it (sub_000F2F90).
static const uint32_t VOX_FIRST = 48u, VOX_POOL = 75u, VOX_ROOM = 0x400u, VOX_STOCK = 59u, VOX_COUNT = SEL_SLOTS - SEL_NEW;
static const uint32_t VOX_RATE = 36000u, VOX_SAMPLES = VOX_RATE * 10u, VOX_BYTES = (VOX_SAMPLES + 63u) / 64u * 36u;
static uint8_t g_vox[0x380000u + VOX_COUNT * (VOX_BYTES + 32u)], g_voxin[VOX_BYTES + 16u];
static uint32_t g_voxn[VOX_COUNT]; static int g_voxed = 0;   // each g_pc's number, 0 = silent, ~0 = no sound of its own
// is the file in mods the engine's (its pool is in front of the samples), and is it already these bytes?
__attribute__((noinline)) static void vox_there(const char* p, uint32_t n, int* there, int* ours, int* same) {
    *there = *ours = *same = 0;
    void* h = CreateFileA(p, 0x80000000u, 1, 0, 3, 0x80, 0);
    if (h == (void*)~(uintptr_t)0) return;
    *there = 1; *same = 1;
    uint32_t at = 0, got = 0, pool = ~0u;
    while (ReadFile(h, g_fc, FBUF, &got, 0) && got) {
        if (!at && got > 0x24u) { uint32_t b = le32r(g_fc + 0x20); if (b >= VOX_ROOM && b < got) pool = b - VOX_ROOM; *ours = pool != ~0u && le32r(g_fc + pool) == VOX_POOL; }
        for (uint32_t i = 0; *same && i < got; i++) if (at + i >= n || g_fc[i] != g_vox[at + i]) *same = 0;
        at += got;
    }
    if (at != n) *same = 0;
    CloseHandle(h);
}
__attribute__((noinline)) static void vox_join() {
    const uint32_t count = g_npc < VOX_COUNT ? g_npc : VOX_COUNT;
    uint32_t want = 0;
    for (uint32_t i = 0; i < count; i++) {
        char rel[120] = "mods\\characters\\", p[700]; sel_cat(rel, g_pc[i].internal, 100); sel_cat(rel, "_voice.ima", 120); path(p, rel);
        g_voxn[i] = ~0u;
        if (GetFileAttributesA(p) != 0xFFFFFFFFu) { g_voxn[i] = 0; want++; }
    }
    char dst[700]; path(dst, "mods\\Sounds\\SFX_FE.abk");
    if (!want && GetFileAttributesA(dst) == 0xFFFFFFFFu) return;
    char t[700]; path(t, "turlin_backup\\select\\SFX_FE.abk");
    uint32_t n = read_file(t, g_vox, 0x380000u), b = n != ~0u && n > 0x2D00u ? le32r(g_vox + 0x20) : 0u;
    if (b < VOX_ROOM || b + 0x18u > n || n == ~0u || le32r(g_vox + b - VOX_ROOM) != VOX_POOL) {
        if (want) logs("selection sounds: no template in turlin_backup\\select (run the Turlin Engine installer): the characters' own are silent\r\n");
        return;
    }
    // the part after the samples (names) moves back as they grow
    static uint8_t tail[0x2000];
    uint32_t size0 = le32r(g_vox + 0x24), tn = n - (b + size0), names = le32r(g_vox + 0x38) - (b + size0);
    if (b + size0 > n || tn > sizeof(tail) || names + 4u > tn || names + 4u + 12u * le32r(g_vox + b + size0 + names) > tn) { logs("selection sounds: the template is damaged (run the Turlin Engine installer)\r\n"); return; }
    for (uint32_t k = 0; k < tn; k++) tail[k] = g_vox[b + size0 + k];
    uint32_t head = le32r(g_vox + b + 8), end = head + le32r(g_vox + b + 12), done = 0;
    for (uint32_t i = 0; i < count; i++) {
        char rel[120] = "mods\\characters\\", p[700]; sel_cat(rel, g_pc[i].internal, 100); sel_cat(rel, "_voice.ima", 120); path(p, rel);
        if (GetFileAttributesA(p) == 0xFFFFFFFFu) continue;
        uint32_t m = read_file(p, g_voxin, sizeof(g_voxin)), ns = m != ~0u && m > 12u ? le32r(g_voxin + 4) : 0u, rate = ns ? le32r(g_voxin + 8) : 0u;
        if (!ns || g_voxin[0] != 'V' || g_voxin[1] != 'O' || g_voxin[2] != 'C' || g_voxin[3] != '1' || ns > VOX_SAMPLES || rate < 1000u || rate > VOX_RATE || m != 12u + (ns + 63u) / 64u * 36u) {
            logs("selection sounds: "); logs(rel); logs(" is not a selection sound of this engine\r\n"); continue;
        }
        for (uint32_t k = 12; k < m; k++) g_vox[b + end + k - 12] = g_voxin[k];
        uint32_t slot = b + 0x18u + 4u * (VOX_STOCK + i); uint8_t* h = g_vox + slot + le32r(g_vox + slot);
        be32w(h + 16, ns); be32w(h + 25, rate); be32w(h + 35, end);
        end += m - 12u; while (end & 31u) g_vox[b + end++] = 0;
        le32w(g_vox + b - VOX_ROOM + 8u + 12u * (VOX_FIRST + i), VOX_STOCK + 1u + i);
        g_voxn[i] = VOX_FIRST + i; done++;
    }
    le32w(g_vox + b + 12, end - head);
    uint32_t size = end; while (size & 127u) g_vox[b + size++] = 0;
    uint32_t grow = size - size0;
    le32w(g_vox + 0x14, le32r(g_vox + 0x14) + grow); le32w(g_vox + 0x24, size);
    for (uint32_t o = 0x30; o <= 0x38; o += 4) if (le32r(g_vox + o)) le32w(g_vox + o, le32r(g_vox + o) + grow);
    for (uint32_t k = 0, c = le32r(tail + names); k < c; k++) { uint8_t* q = tail + names + 8 + 12 * k; le32w(q, le32r(q) + grow); }
    for (uint32_t k = 0; k < tn; k++) g_vox[b + size + k] = tail[k];
    n = b + size + tn;
    int there, ours, same; vox_there(dst, n, &there, &ours, &same);
    if (!there && !done) return;
    if (there && !ours) {
        if (!want) return;
        for (uint32_t i = 0; i < count; i++) if (g_voxn[i] != ~0u) g_voxn[i] = 0;
        logs("selection sounds: mods\\Sounds\\SFX_FE.abk is there already and is not the engine's - left alone, so the characters' own are silent\r\n"); return;
    }
    int r = same ? 0 : write_if_changed(dst, g_vox, n);
    if (r < 0) { for (uint32_t i = 0; i < count; i++) if (g_voxn[i] != ~0u) g_voxn[i] = 0; logs("selection sounds: could not write mods\\Sounds\\SFX_FE.abk\r\n"); return; }
    logs("selection sounds: "); logn(done); logs(r ? " character(s) with their own, wrote mods\\Sounds\\SFX_FE.abk (" : " character(s) with their own, mods\\Sounds\\SFX_FE.abk is up to date ("); logn(n); logs(" bytes)\r\n");
}
static void vox_boot() { if (g_voxed) return; g_voxed = 1; turlin_boot(); vox_join(); }
static uint32_t vox_number(const char* internal) {
    vox_boot();
    for (uint32_t i = 0; i < g_npc && i < VOX_COUNT; i++) if (s_ieq(g_pc[i].internal, internal)) return g_voxn[i];
    return ~0u;
}
// sub_000DD230(name) loads a template file (Misc\<name>.NOT; "NOT\x10" magic, version 1): "global" at boot, from sub_000DD550,
// is the first shared file the game opens. (sub_00065AA0 is NOT it: that one reads <name>.nhc.)
X86_EXTERN_FUNC(__imp__sub_000DD230);
X86_FUNC(sub_000DD230) { turlin_boot(); __imp__sub_000DD230(ctx, base); }

// ---- falling debris without the shared cooldown (v48) ----
// cDebrisFall's trigger (sub_0025EDFC: script object in ecx, ret 0x20) opens with a cooldown shared by EVERY debris spawner
// in the level: if the game clock [0x49E924] is below [0x5495F8] it returns, else it sets [0x5495F8] = clock + 2000 ms. So
// however many spawners a stage fires, one may start every 2 seconds (found on Grand Central (Doom's Lair): 78 firings in
// 12 s dropped about 6 pieces). A stage opts out per spawner with script parameter 6 = 2 (stock scenes use 0 or 1, and the
// game only tests it for zero): that spawner neither waits for the cooldown nor starts it for the others. Stock stages are
// untouched. Script parameters: count at [obj+0x10], 8-byte (type, value) pairs at [obj+0x14]; type 1 = int.
X86_EXTERN_FUNC(__imp__sub_0025EDFC);
X86_FUNC(sub_0025EDFC) {
    uint32_t self = ctx.ecx, keep = X86_MEM32(0x5495F8u), n = X86_MEM32(self + 0x10u), p = X86_MEM32(self + 0x14u);
    bool open = n > 6u && p && X86_MEM32(p + 48u) == 1u && X86_MEM32(p + 52u) == 2u;
    if (open) X86_MEM32(0x5495F8u) = 0;
    __imp__sub_0025EDFC(ctx, base);
    if (open) X86_MEM32(0x5495F8u) = keep;
}
// ---- shattering breakables (v50) ----
// The game's break (sub_000A65E0: object in ecx, ret 0x14) turns every mesh of the broken model whose material has meshType 12-21
// into its own piece (sub_000580D0, cdecl, the new object in eax) and throws each at 5 m/s along (piece body's origin - parent
// body's origin). Every piece is spawned at the parent's own transform, so that difference is zero for all of them and they all
// leave straight up together: a pane of glass moves as one disc. A breakable opts in with "shatter" in its model name: its pieces
// then leave along (the parent's ORIGIN -> the middle of the pieces), spreading away from that middle, with a random part and a
// random spin: the stage chooses the direction by putting the object's origin just behind the glass. Stock props are untouched.
// Rigid body = [obj+408], motion = [body+80] (Havok 3.0 hkMotion): origin +96, centre of mass in the world +128, linear
// velocity +208, angular velocity +224.
X86_EXTERN_FUNC(__imp__sub_000580D0);
X86_EXTERN_FUNC(__imp__sub_000A65E0);
static uint32_t g_shP[192], g_shN = 0, g_shOn = 0, g_shSeed = 0x2545F491u, g_shLog = 0;
static float sh_rnd() { g_shSeed = g_shSeed * 1664525u + 1013904223u; return (float)((g_shSeed >> 8) & 0xFFFFu) / 32767.5f - 1.f; }   // -1..1
static bool sh_ok(float v) { return v == v && v > -1.0e5f && v < 1.0e5f; }
static void sh_name(uint8_t* base, uint32_t model, char* nm); static uint32_t sh_model(uint8_t* base, uint32_t obj);
static uint32_t g_brlog = 0;      // v110: break / piece logging (steel fists research: how the game breaks a car, what its pieces are)
X86_FUNC(sub_000580D0) {
    uint32_t pa[11]; for (uint32_t k = 0; k < 11u; k++) pa[k] = X86_MEM32(ctx.esp + 4u + 4u * k);
    __imp__sub_000580D0(ctx, base);
    if (g_brlog < 300u) {
        g_brlog++; char nm[48]; sh_name(base, sh_model(base, ctx.eax), nm);
        logs("break: piece spawned "); logx(ctx.eax); logs(" \""); logs(nm); logs("\" args");
        for (uint32_t k = 0; k < 11u; k++) { logs(" "); logx(pa[k]); }
        logs("\r\n"); flush_log();
    }
    if (g_shOn && ctx.eax && g_shN < 192u) g_shP[g_shN++] = ctx.eax;
}
// ---- linked breakables (v52) ----
// A stage can tie breakables together: when an object whose model name contains "linkhub" breaks (its pieces spawn), every object
// whose model name contains "link" breaks with it (the Clock Tower's pillar takes the four clock faces along). The linked objects
// are noted when the game builds their collision (sub_000A5DC0: cdecl model, .., .., object, .., ..; called for each breakable as
// it is set up) and checked again before use; each is broken with the hub's own break arguments.
static int gptr(uint32_t v);
X86_EXTERN_FUNC(__imp__sub_000A5DC0);
static uint32_t g_lk[16], g_lkn = 0, g_lkBusy = 0, g_lkLog = 0;
static uint32_t g_pm[32], g_pmn = 0; static uint8_t g_pmk[32]; static uint8_t g_pmid[32]; static uint32_t g_pmreg = 0; static int g_pmreg_log = 0;      // v71: 32 slots, cleared when a new stage loads      // v69: g_pmid = the digit after "pymdest" (which place)
      // v53: size objects (model name has "pymgrow" / "pymshrink")
static void sh_name(uint8_t* base, uint32_t model, char* nm) {
    nm[0] = 0; if (!gptr(model)) return;
    for (uint32_t i = 0; i < 47u; i++) { char c = (char)X86_MEM8(model + 140u + i); if (c >= 'A' && c <= 'Z') c = (char)(c + 32); nm[i] = c; nm[i + 1] = 0; if (!c) break; }
}
static bool sh_has(const char* nm, const char* w) {
    for (uint32_t i = 0; nm[i]; i++) { uint32_t k = 0; while (w[k] && nm[i + k] == w[k]) k++; if (!w[k]) return true; }
    return false;
}
static uint32_t sh_model(uint8_t* base, uint32_t obj) {
    if (!gptr(obj)) return 0;
    uint32_t mi = X86_MEM32(obj + 732u), in = X86_MEM32(obj + 460u);
    return gptr(mi) ? X86_MEM32(mi) : gptr(in) ? X86_MEM32(in) : 0u;
}
// v101: small light markers: every stage object whose model name has "turlight_<word>_" gets controller turLight_<word> (started,
// and started again every 2 s when its effect is gone, as the v96 effect markers). Own list of 96 (the size objects' 32 stay theirs),
// started afresh at each stage load (objects are listed in one burst at load: more than 3 s since the last one = a new load).
static void g_cd_dead_add(uint32_t o); static void g_cd_dead_clear();
static uint32_t g_tl[96], g_tln = 0, g_tlreg = 0; static char g_tlw[96][20]; static int g_tl_log = 0, g_tl_off = -1;
static void tl_add(uint8_t* base, uint32_t obj, const char* nm) {
    uint32_t nowc = X86_MEM32(0x49E924u);
    if (!g_tlreg || nowc < g_tlreg || nowc - g_tlreg > 3000u) { for (uint32_t i = 0; i < 96u; i++) g_tl[i] = 0; g_tln = 0; g_tl_log = 0; g_cd_dead_clear(); }
    g_tlreg = nowc ? nowc : 1u;
    for (uint32_t i = 0; i < 96u; i++) if (g_tl[i] == obj) return;
    const char* w = 0; for (uint32_t i = 0; nm[i]; i++) { const char* k = "turlight_"; uint32_t j = 0; while (k[j] && nm[i + j] == k[j]) j++; if (!k[j]) { w = nm + i + j; break; } }
    if (!w || !*w) return;
    if (w[0] == 'p' && w[1] == 'c' && w[2] == 'a' && w[3] == 'n') return;
    if (g_tln >= 96u) { if (g_tl_log < 30) { g_tl_log++; logs("small lights: more than 96 markers, "); logs(nm); logs(" left out\r\n"); flush_log(); } return; }
    char* d = g_tlw[g_tln]; const char* pre = "turLight_"; uint32_t k = 0; for (; pre[k]; k++) d[k] = pre[k];
    for (uint32_t j = 0; w[j] && w[j] != '_' && w[j] != '.' && k < 19u; j++) d[k++] = w[j];
    d[k] = 0; g_tl[g_tln++] = obj;
    if (g_tl_log < 30) { g_tl_log++; logs("small lights: marker "); logs(nm); logs(" -> "); logs(d); logs("\r\n"); flush_log(); }
}
static void sf_register(uint8_t* base, uint32_t obj, const char* nm);
static void ck_register(uint8_t* base, uint32_t obj, const char* nm);
static void cg_register(uint8_t* base, uint32_t obj, const char* nm);
X86_FUNC(sub_000A5DC0) {
    uint32_t model = X86_MEM32(ctx.esp + 4u), obj = X86_MEM32(ctx.esp + 16u);
    if (gptr(obj) && gptr(model)) {
        char nm[48]; sh_name(base, model, nm);
        int pk = sh_has(nm, "pymgrow") ? 1 : sh_has(nm, "pymshrink") ? 2 : sh_has(nm, "pymtunnel") ? 3 : sh_has(nm, "pymhome") ? 4 : sh_has(nm, "pymdest") ? 5 : sh_has(nm, "pymhover") ? 6 : sh_has(nm, "pymfx_") ? 7 : 0;      // v96: 7 = effect marker      // v53: size objects; v55: the tunnel, its home and its destinations (see pym_tick)
        if (pk) {
            // v71: a REMATCH loads the stage again: the old list (16 slots, never cleared) kept the first match's objects, some of
            // whose addresses the new ones reuse ("known", so not listed again, possibly as another kind) -> the tunnel stopped working.
            // Objects are listed in one burst at load: more than 3 s since the last one = a new load = start a fresh list.
            uint32_t nowc = X86_MEM32(0x49E924u);
            if (!g_pmreg || nowc < g_pmreg || nowc - g_pmreg > 3000u) {
                for (uint32_t i = 0; i < 32u; i++) { g_pm[i] = 0; g_pmk[i] = 0; g_pmid[i] = 0; }
                g_pmn = 0; g_pmreg_log = 0;
                logs("size objects: a new stage load, the list starts again\r\n");
            }
            g_pmreg = nowc ? nowc : 1u;
            bool known = false; for (uint32_t i = 0; i < 32u; i++) known = known || g_pm[i] == obj;
            if (!known) {
                uint8_t id = 0;
                if (pk == 7) id = sh_has(nm, "pymfx_fproj") ? 2 : sh_has(nm, "pymfx_fire") ? 1 : 0;      // v96: which effect
                if (pk == 5) for (uint32_t i = 0; nm[i]; i++) { const char* w = "pymdest"; uint32_t k = 0; while (w[k] && nm[i + k] == w[k]) k++; if (!w[k]) { char c = nm[i + k]; if (c >= '1' && c <= '8') id = (uint8_t)(c - '0'); break; } }
                g_pm[g_pmn % 32u] = obj; g_pmk[g_pmn % 32u] = (uint8_t)pk; g_pmid[g_pmn % 32u] = id; g_pmn++;
                if (g_pmreg_log < 40) { g_pmreg_log++; logs("size objects: listed "); logs(nm); logs(" (kind "); logn((uint32_t)pk); logs(") object "); logx(obj); logs("\r\n"); flush_log(); }
            }
        }
        if (sh_has(nm, "turlight_")) tl_add(base, obj, nm);      // v101: a small light marker
        if (sh_has(nm, "turcage_") || sh_has(nm, "turrope_")) cg_register(base, obj, nm);      // v122: a piece of the wrestling cage
        if (sh_has(nm, "turglove_") || sh_has(nm, "turhalf_")) sf_register(base, obj, nm);
        if (sh_has(nm, "turchair")) ck_register(base, obj, nm);      // v131: a weapon chair's holder      // v112: a steel fists glove; v113: a torn car half
        if (sh_has(nm, "link") && !sh_has(nm, "linkhub")) {
            bool known = false; for (uint32_t i = 0; i < 16u; i++) known = known || g_lk[i] == obj;
            if (!known) { g_lk[g_lkn % 16u] = obj; g_lkn++; }
        }
    }
    __imp__sub_000A5DC0(ctx, base);
}
X86_FUNC(sub_000A65E0);
struct SupObj { uint32_t obj, model, first, last; uint8_t kind, rule, gone, broke; float p0[3]; int nsup; int16_t sup[4]; };
static SupObj g_so[128]; static int g_son = 0, g_so_paired = 0, g_so_log = 0;
static void link_break(X86Context& ctx, uint8_t* base, const uint32_t* a) {
    uint32_t done = 0; g_lkBusy = 1;
    for (uint32_t i = 0; i < 16u; i++) {
        uint32_t obj = g_lk[i]; if (!gptr(obj) || !(X86_MEM32(obj + 672u) & 64u)) continue;      // 64 = can break (the game's own test)
        char nm[48]; sh_name(base, sh_model(base, obj), nm);
        if (!sh_has(nm, "link") || sh_has(nm, "linkhub")) { g_lk[i] = 0; continue; }           // not ours any more (another match)
        X86Context saved = ctx;
        X86_PUSH32(a[4]); X86_PUSH32(a[3]); X86_PUSH32(a[2]); X86_PUSH32(a[1]); X86_PUSH32(a[0]); X86_PUSH32(0u);
        ctx.ecx = obj;
        sub_000A65E0(ctx, base);
        ctx = saved; done++;
    }
    g_lkBusy = 0;
    if (g_lkLog < 8u) { g_lkLog++; logs("link: the hub broke, "); logn(done); logs(" linked object(s) broken with it\r\n"); flush_log(); }
}
X86_FUNC(sub_000A65E0) {
    uint32_t self = ctx.ecx, model = sh_model(base, self);
    for (int i = 0; i < g_son; i++) if (g_so[i].obj == self && g_so[i].kind == 2 && !g_so[i].gone) g_so[i].gone = 3;      // v182: a support breaks
    if (g_brlog < 300u) {      // v110: every break, with its 5 arguments and what is breaking
        g_brlog++; char bn[48]; sh_name(base, model, bn);
        logs("break: "); logx(self); logs(" \""); logs(bn); logs("\" flags672 "); logx(gptr(self) ? X86_MEM32(self + 672u) : 0); logs(" args");
        for (uint32_t k = 0; k < 5u; k++) { logs(" "); logx(X86_MEM32(ctx.esp + 4u + 4u * k)); }
        logs("\r\n"); flush_log();
    }
    bool on = false, hub = false; char nm[48]; nm[0] = 0;
    if (model && !g_shOn) { sh_name(base, model, nm); on = sh_has(nm, "shatter"); hub = !g_lkBusy && sh_has(nm, "linkhub"); }
    if (!on && !hub) { __imp__sub_000A65E0(ctx, base); return; }
    uint32_t arg[5]; for (uint32_t k = 0; k < 5u; k++) arg[k] = X86_MEM32(ctx.esp + 4u + 4u * k);
    if (!on) {       // a hub that does not shatter: only count its pieces, then take the linked objects along
        g_shOn = 1; g_shN = 0;
        __imp__sub_000A65E0(ctx, base);
        g_shOn = 0; uint32_t n = g_shN; g_shN = 0;
        if (n) link_break(ctx, base, arg);
        return;
    }
    float o[3] = { 0.f, 0.f, 0.f }; bool have = false;
    { uint32_t b = X86_MEM32(self + 408u), m = b ? X86_MEM32(b + 80u) : 0;      // the parent's origin, read BEFORE the break swaps its body
      if (m) { for (int k = 0; k < 3; k++) o[k] = X86_MEMF32(m + 96u + 4u * k); have = sh_ok(o[0]) && sh_ok(o[1]) && sh_ok(o[2]); } }
    g_shOn = 1; g_shN = 0;
    __imp__sub_000A65E0(ctx, base);
    g_shOn = 0;
    // v51: the axis = parent origin -> the middle of the pieces (the stage puts the origin just behind the glass); each piece leaves
    // at 6 m/s along it, plus up to 3.5 m/s away from the middle in proportion to its distance, plus a random 2 m/s and a spin.
    uint32_t done = 0, nc = 0; float mid[3] = { 0.f, 0.f, 0.f }, ax[3] = { 0.f, 0.f, 0.f }; bool axis = false;
    for (uint32_t i = 0; i < g_shN; i++) {
        uint32_t pc = g_shP[i], b = X86_MEM32(pc + 408u), m = b ? X86_MEM32(b + 80u) : 0; if (!m) continue;
        float c[3]; for (int k = 0; k < 3; k++) c[k] = X86_MEMF32(m + 128u + 4u * k);
        if (!(sh_ok(c[0]) && sh_ok(c[1]) && sh_ok(c[2]))) continue;
        for (int k = 0; k < 3; k++) mid[k] += c[k]; nc++;
    }
    if (nc && have) {
        for (int k = 0; k < 3; k++) { mid[k] /= (float)nc; ax[k] = mid[k] - o[k]; }
        float len = __builtin_sqrtf(ax[0] * ax[0] + ax[1] * ax[1] + ax[2] * ax[2]);
        if (len > 0.05f && len < 200.f) { for (int k = 0; k < 3; k++) ax[k] /= len; axis = true; }
    }
    for (uint32_t i = 0; i < g_shN; i++) {
        uint32_t pc = g_shP[i]; if (!X86_MEM8(pc + 17u)) continue;               // the game's own test: a piece that moves
        uint32_t b = X86_MEM32(pc + 408u), m = b ? X86_MEM32(b + 80u) : 0; if (!m) continue;
        float r[3] = { 0.f, 0.f, 0.f };
        if (axis) {
            for (int k = 0; k < 3; k++) r[k] = X86_MEMF32(m + 128u + 4u * k) - mid[k];
            if (!(sh_ok(r[0]) && sh_ok(r[1]) && sh_ok(r[2]))) r[0] = r[1] = r[2] = 0.f;
            float rl = __builtin_sqrtf(r[0] * r[0] + r[1] * r[1] + r[2] * r[2]), k2 = 0.5f;
            if (rl * k2 > 3.5f) k2 = 3.5f / rl;
            for (int k = 0; k < 3; k++) r[k] *= k2;
        }
        for (int k = 0; k < 3; k++) {
            X86_MEMF32(m + 208u + 4u * k) = (axis ? 6.f * ax[k] + r[k] : 0.f) + 2.f * sh_rnd();
            X86_MEMF32(m + 224u + 4u * k) = 7.f * sh_rnd();
        }
        if (!axis) X86_MEMF32(m + 216u) = 3.f + 2.f * sh_rnd();                  // no direction known: a hop up, as the game does
        done++;
    }
    uint32_t spawned = g_shN;
    if (g_shLog < 12u) { g_shLog++; logs("shatter: "); logs(nm); logs(axis ? " (axis known) " : have ? " (origin known, no axis) " : " (no origin) "); logn(done); logs(" of "); logn(g_shN); logs(" pieces thrown\r\n"); flush_log(); }
    g_shN = 0;
    if (hub && spawned) link_break(ctx, base, arg);
}
// ---- end of the self-contained characters ----
// ---- stage materials ----
// The game's materials are text definitions (Materials\Shaders\*.nsa: name { shader masked|alpha|glass|add|... texture ... }), read once
// at boot by sub_001D7AB0 as four fixed files (shaders, editor, constraints, definitions) through sub_001D6CB0(name, 0x63).
// A world material with no definition draws as a plain opaque texture. Stage packs bring their own definitions as
// mods\Stages\*.nsa; they are joined into mods\Materials\Shaders\turlin.nsa here, just before the game reads its materials, and
// that file is loaded as a fifth one (nothing of the game's or ImperfectLab's shaders.nsa is touched).
X86_EXTERN_FUNC(__imp__sub_001D7AB0);
static void flip_init(X86Context& ctx, uint8_t* base, const uint8_t* txt, uint32_t len);
static void sup_init(const uint8_t* txt, uint32_t len);
static void wc_init(const uint8_t* txt, uint32_t len);      // v189
static void wc_note(uint32_t actor, uint32_t now);
X86_EXTERN_FUNC(sub_001D6CB0);
__attribute__((noinline)) static uint32_t nsa_build() {
    char p[700];
    static uint8_t fd[600]; static char names[96][80]; uint32_t nn = 0, n = 0;
    static const char* DIRS[2] = { "mods\\Stages\\", "mods\\characters\\" };   // stage packs, and each self-contained character's materials
    for (int dno = 0; dno < 2; dno++) {
        char pat[80]; scpy(pat, DIRS[dno], 80); sel_cat(pat, "*.nsa", 80); path(p, pat);
        void* h = FindFirstFileA(p, fd);
        if (h == (void*)~(uintptr_t)0) continue;
        do { if (!(fd[0] & 0x10) && nn < 96) { scpy(names[nn], DIRS[dno], 80); sel_cat(names[nn], (const char*)fd + 44, 80); nn++; } } while (FindNextFileA(h, fd));
        FindClose(h);
    }
    for (uint32_t i = 1; i < nn; i++) for (uint32_t j = i; j > 0; j--) {
        const char *a = names[j - 1], *c = names[j]; uint32_t k = 0; while (a[k] && up(a[k]) == up(c[k])) k++;
        if (up(a[k]) > up(c[k])) { char t[80]; scpy(t, a, 80); scpy(names[j - 1], c, 80); scpy(names[j], t, 80); } else break;
    }
    const char* hd = "; built by Turlin Engine at every start from mods\\Stages\\*.nsa and mods\\characters\\*.nsa - do not edit\r\n";
    for (uint32_t i = 0; hd[i]; i++) g_fb[n++] = (uint8_t)hd[i];
    for (uint32_t i = 0; i < nn; i++) {
        const char* rel = names[i]; char sp[700];
        path(sp, rel); uint32_t m = read_file(sp, g_fa, FBUF / 2);
        if (m == ~0u || n + m + 8 > FBUF) { logs("materials: could not read "); logs(rel); logs("\r\n"); continue; }
        g_fb[n++] = '\r'; g_fb[n++] = '\n';
        // v99: the game's material reader HANGS at boot on a line ending in a lone LF / CR, or on a line over ~500 characters
        // (both found by boot tests 2026-11-18). Every file is copied with CRLF line ends, and over-long lines are cut at 500 (496 is known to work).
        uint32_t fixed_eol = 0, cut = 0, col = 0;
        for (uint32_t k = 0; k < m && n + 4 < FBUF; k++) {
            uint8_t c = g_fa[k];
            if (c == '\r' || c == '\n') {
                if (c == '\r' && k + 1 < m && g_fa[k + 1] == '\n') k++; else fixed_eol++;
                g_fb[n++] = '\r'; g_fb[n++] = '\n'; col = 0; continue;
            }
            if (col >= 500) { if (col == 500) cut++; col++; continue; }
            g_fb[n++] = c; col++;
        }
        g_fb[n++] = '\r'; g_fb[n++] = '\n';
        logs("materials: "); logs(names[i]);
        if (fixed_eol) { logs(" (line ends fixed: "); logn(fixed_eol); logs(")"); }
        if (cut) { logs(" (LINES OVER 500 CHARACTERS CUT: "); logn(cut); logs(")"); }
        logs("\r\n");
    }
    path(p, "mods\\Materials\\Shaders\\turlin.nsa");
    int r = write_if_changed(p, g_fb, n);
    if (r < 0) logs("stage materials: could not write mods\\Materials\\Shaders\\turlin.nsa (run the Turlin Engine installer once)\r\n");
    return nn;
}
X86_FUNC(sub_001D7AB0) {
    uint32_t was = X86_MEM32(0x52536Cu);
    if (!was) { turlin_boot(); nsa_build(); }
    __imp__sub_001D7AB0(ctx, base);
    if (!was) {   // the fifth file: "turlin" lent the place of the game's "editor" name (same length) for one call
        static const char mine[7] = "turlin"; char keep[7];
        for (int i = 0; i < 7; i++) { keep[i] = (char)X86_MEM8(0x442140u + i); X86_MEM8(0x442140u + i) = (uint8_t)mine[i]; }
        X86Context saved = ctx;
        X86_PUSH32(0x63u); X86_PUSH32(0x442140u); X86_PUSH32(0u);
        sub_001D6CB0(ctx, base);
        uint32_t ok = ctx.eax;
        ctx = saved;
        for (int i = 0; i < 7; i++) X86_MEM8(0x442140u + i) = (uint8_t)keep[i];
        logs(ok ? "stage materials: turlin.nsa loaded\r\n" : "stage materials: turlin.nsa not loaded\r\n");
        if (ok) { char tp[700]; path(tp, "mods\\Materials\\Shaders\\turlin.nsa"); uint32_t tn = read_file(tp, g_fa, FBUF); if (tn != ~0u) { flip_init(ctx, base, g_fa, tn); sup_init(g_fa, tn); wc_init(g_fa, tn); } }
    }
}

// ---- v49: flipbook materials (animated textures for stages: crowds, screens, signs, fire) ----
// A stage's .nsa can carry lines the game reads as comments:
//     ;turlin frames <material> <frames a second> <frame material> <frame material> ...
// Every material (the animated one and each frame) is an ordinary definition in the same .nsa, so the game makes each frame's texture
// handle at boot (sub_001D34A0, by name; a bundle .xpr with that name fills it when the stage loads). Every frame, the animated
// material's texture handle (shader object +0x18, what its draw method binds) is pointed at the current frame's handle.
// Material lookup: sub_00277DD0(table [0x52535C], name) cdecl -> shader object.
X86_EXTERN_FUNC(sub_00277DD0);
static int gptr(uint32_t v);
static const int FLIP_MAX = 32, FLIP_FRAMES = 48;
struct Flip { uint32_t mat; uint32_t keep; float fps; int n; uint32_t tex[FLIP_FRAMES]; };
static Flip g_flip[FLIP_MAX];
static int g_flipn;
static double g_flipt;
static uint32_t flip_lookup(X86Context& ctx, uint8_t* base, uint32_t gname, const char* name) {
    uint32_t i = 0; for (; name[i] && i < 63; i++) X86_MEM8(gname + i) = (uint8_t)name[i]; X86_MEM8(gname + i) = 0;
    uint32_t tbl = X86_MEM32(0x52535Cu); if (!gptr(tbl)) return 0;
    X86Context saved = ctx;
    X86_PUSH32(gname); X86_PUSH32(tbl); X86_PUSH32(0u);
    sub_00277DD0(ctx, base);
    uint32_t r = ctx.eax;
    ctx = saved;
    return gptr(r) ? r : 0u;
}
__attribute__((noinline)) static void flip_init(X86Context& ctx, uint8_t* base, const uint8_t* txt, uint32_t len) {
    g_flipn = 0;
    static uint32_t s_gname; if (!s_gname) s_gname = guest_malloc(ctx, base, 80u);
    if (!s_gname) return;
    static const char KEY[] = ";turlin frames ";
    for (uint32_t i = 0; i < len; ) {
        uint32_t e = i; while (e < len && txt[e] != '\n' && txt[e] != '\r') e++;
        uint32_t k = 0; while (KEY[k] && i + k < e && up((char)txt[i + k]) == up(KEY[k])) k++;
        if (!KEY[k] && g_flipn < FLIP_MAX) {
            char w[2 + FLIP_FRAMES][64]; int nw = 0; uint32_t p = i + k;
            while (p < e && nw < 2 + FLIP_FRAMES) {
                while (p < e && (txt[p] == ' ' || txt[p] == '\t')) p++;
                uint32_t q = 0; while (p < e && txt[p] != ' ' && txt[p] != '\t' && q < 63) w[nw][q++] = (char)txt[p++];
                while (p < e && txt[p] != ' ' && txt[p] != '\t') p++;
                w[nw][q] = 0; if (q) nw++;
            }
            Flip& f = g_flip[g_flipn];
            float fps = 0.f; { const char* c = w[1]; float frac = 0.f, sc = 1.f; int dot = 0; for (; nw > 1 && *c; c++) { if (*c == '.') dot = 1; else if (*c >= '0' && *c <= '9') { if (dot) { sc *= 0.1f; frac += (*c - '0') * sc; } else fps = fps * 10.f + (*c - '0'); } } fps += frac; }
            f.mat = nw > 2 ? flip_lookup(ctx, base, s_gname, w[0]) : 0u; f.fps = fps; f.n = 0;
            if (f.mat) {
                f.keep = X86_MEM32(f.mat + 0x18u);
                for (int j = 2; j < nw; j++) {
                    uint32_t m = flip_lookup(ctx, base, s_gname, w[j]); uint32_t t = m ? X86_MEM32(m + 0x18u) : 0u;
                    if (gptr(t)) f.tex[f.n++] = t; else { logs("flipbook: no material/texture "); logs(w[j]); logs("\r\n"); }
                }
            }
            logs("flipbook: "); logs(nw ? w[0] : "?");
            if (f.mat && f.n && fps > 0.f) { logs(" "); logn((uint32_t)f.n); logs(" frames at "); logn((uint32_t)(fps + 0.5f)); logs(" a second\r\n"); g_flipn++; }
            else logs(f.mat ? " skipped (no frames or no speed)\r\n" : " skipped (material not found)\r\n");
        }
        i = e; while (i < len && (txt[i] == '\n' || txt[i] == '\r')) i++;
    }
    g_flipt = 0.0;
}
static void flip_tick(uint8_t* base, uint32_t clock) {
    if (!g_flipn) return;
    float dt = X86_MEMF32(clock + 0x30u);
    if (dt > 0.f && dt < 1.f) g_flipt += dt;
    if (g_flipt > 86400.0) g_flipt = 0.0;
    for (int i = 0; i < g_flipn; i++) {
        Flip& f = g_flip[i];
        uint32_t k = (uint32_t)(g_flipt * f.fps) % (uint32_t)f.n;
        X86_MEM32(f.mat + 0x18u) = f.tex[k];
    }
}
void roster_init(X86Context& ctx, uint8_t* base) {
    roster_ready = 1;
    turlin_boot();
    logs("roster extension v201 (ImperfectLab own selection sounds: mods\\characters\\<internal>_voice.ima plays when the character is picked, joined into mods\\Sounds\\SFX_FE.abk at every start); v200 (ImperfectLab enhanced cloth: a piece hangs as one sheet, outside the body); v199 (ImperfectLab enhanced cloth: an alpha material whose texture is named clothz* writes depth, so fog and clouds behind it stay behind it); v198 (ImperfectLab ranged pickup stretch: .props \"pull\" sends the hand to the object and back with it); v197 (ImperfectLab cel shading: a charlight material whose texture2 is named cel_* is drawn with mods\\Shaders\\cel*); v196 (ImperfectLab blood colors: <internal>.blood names the character's copies of the game's blood effects, started in their place while it is hit or finished when the blood add-on is absent; BLOOD takes a second number for the alternate costume; v195: ImperfectLab shots from a prop: event 0x4E 89 launches PLAYER field 178 once, keeping the move's own pick, launch effect, marker and energy, and 90 puts them back; a marker-5 launch is the super throw's own gun only for a character with a .gunprop; .props takes up to 4 \"pierce\" lines); v194c (a grenade shows in the hand again when its throw motion restarts with no other motion between); v194b (a grenade's fuse is told apart from an earlier one's at the same address by the entity id); v194 (ImperfectLab grenades for any character, mods\\characters\\<internal>.grenade: the bone shows only in the listed moves until their throw time, pick 88 launches PLAYER field 177, a grenade explodes on whatever it hits and its blast stands upright, on a hit or its fuse); v193 (a gun's muzzle flash: the ground shot starts PLAYER field 94 + the .gun entry's flash index, as the attack shots' clips pick it, so the base's own shots keep field 94); v192 (.props for any character, not only gun characters); v191 (a gun's single bullets aim at the opponent again, only bursts and the super throw's own-gun shot fly straight out); v190 (the left bumper also from the keyboard key in settings.toml; stage objects of the last stage dropped when freed; merged with v48-v50: baton return; air throw; shield throw; gliding; cloth hidden under Z; chairs and blood read from mods only); v189 (wall cut-away: a stage's .nsa line \";turlin wallcut <outer box> <inner box> <reach>\" leaves the outside of a building's walls out of a view where the camera looks through them at a fighter - the Church); v188 (candlelight on fighters and objects: stronger, and in the rhythm of the candle's floor pool); v187b (fire styles deeper and faster); v187 (fire light styles: the game's light groups 10-15 flicker like fire, for materials with \"lightstyle 10\" .. \"lightstyle 15\"); v186 (candle flicker where each light is handed to the renderer (sub_00022970); a broken candelabra's light goes dark); v185 (candle flicker on the light list records the game really draws from: floor, walls and fighters); v184b (the steady candle lights much weaker (they washed the flicker out), the candlelight on fighters stronger and deeper); v184 (candlelight: fighters and objects within 8 m of a candle marker get a warm glow that flickers like fire); v183h (candle flicker also scales the light record's float colour (+0x140); its values logged); v183g (candle flicker drives the drawn strength +0x130 and reach +0x13C of the light; the Church's flames are flipbook cards); v183f (candle fire, dust and haze drawn up to 80 m away: rendermax is a distance and 8 m hid the flames; halo stronger); v183e (a wick kind: a small moving fire per candle wick marker; the candle flicker in the light's own update sub_00254D50, with the first lights logged); v183d (candles: moving flames at each wick (marker attachments 21 / 1-3) and a flickering light: lights of intensity 3.98 flicker (the game ignores lightstyle)); v183c (an object without a group at +0x24 is not given its first update, which would crash); v183b (the candle / dust / haze kinds are added even when mods\\turlin_lights.nfx replaces the small lights block); v183 (small light kinds candle (flickering, with a halo), dust (drifting motes) and haze (faint smoke banks); a light marker held by a support goes out when the support goes); v182c (every object is checked alive before the engine breaks or removes it; the shattered screen and its light go with the game's own remove); v182b (a held object with no broken pieces shatters (glassWallFX) and goes, its light marker too); v182 (stage objects held up by supports: a .nsa line \";turlin supports <breaks> <support> <metres>\" breaks the held object when a support is moved, tipped, broken or gone - the Avengers Lab's console screens); v181 (.character \"TINT <rgb> [<mult> <add>]\": the select screen's background colour behind an added character, written into mods\\Apt\\clash\\gamelib\\bg_main.big at every start from the installer's template); v180 (the log file is appended to instead of rewritten whole at every line (hitches); the light probe only with mods\\turlin_light_probe.txt); v179 (PymTech Lab: a fighter back to life is watched for 10 s like after a trip, a drop of more than 60 health at once undone; a new round while away is watched like a trip back; big health drops logged; the trip down no longer moves the health / energy / meter fields; the log keeps going past 256 KB, dropping its oldest lines); v178 (MK9 blood: floor blood stays: blood stains never fade, 1600 of them in the engine's own pools, a stain on top of one already there is not added again; the splash sprites a little darker in mods\\turlin_blood.nfx); v177 (MK9 blood: hit points and the streak contacts on the guest stack accepted (wounds and streak stains work), floor rays skip hits inside a fighter so no stains float); v176 (MK9 blood: floor stains also from a ray down under each blood burst, blade burst and wound drip; blood counters in the log every 5 s); v175 (MK9 blood, the rest: blade drops off the attacker's blade, floor stains and splashes where the streaks land, Magneto hit as flesh, the finisher blood cue, the wound on the real hit victim); v174 (MK9 blood: mods\\turlin_blood.nfx replaces/adds the game's blood effects; blood coloured per fighter; blade wounds drip for 5 s, the drips splash on the floor; .character \"BLOOD <n>\"); v173 (.gunprop \"alsohand <motion> <hand bone> <12 numbers>\": the super throw's own gun is in that hand for that move, placed by the 12 numbers first (Punisher's Deagle in the right hand for the dodge super attack, 93); v172 the .props reader's number list is static: v170/v171 did not link (__chkstk), so the game kept v169, which reads only 16 prop lines and lost nowallup, walldive, fuse...); v171 .props \"grip <bone> <motion> <12 numbers>\": a move with its own hold on a prop in the hand (Punisher's knives in the air power grab, from the Prop Placer); v170 .props: up to 32 prop lines, 8 KB (Punisher's knives in the Wolverine air power grab too); v169 a grenade prop also shows in the hand during the air super (SuperJumpAttack) until thrown (Punisher's Human Torch air super throws his grenade); v168 gun launch effects: the launch starts PLAYER field 94 + [ctrl+0x42A] at the muzzle, so field 94 is a gun's muzzle flash; the super throw's own-gun shot uses it too, a grenade throw does not (Punisher's punisher_mf); v167 .props \"throwshotangle <degrees>\": the super throw's own-gun shot flies up at that angle (Punisher 45); v166 an opponent out of the walldive range gets the normal power wall dive (40 m down, 40 m ahead, no homing), not a drop; v165 the power wall attack also homes on an opponent less than 2 m below, within the walldive range; v164 .props \"walldive <m>\": the power wall attack homes on the opponent only within that distance across, else drops nearly straight down (Punisher, 4.6 m = 15 ft); v163 the arm's reach for the gun no longer swings the super throw's own gun (Punisher's holstered Deagle came along when the shotgun was drawn); v162 .props: up to 16 prop lines (Punisher's knives in the Wolverine power drop too); v161 .props \"throwshot <health>\": the super throw's own-gun shot takes that much health off the fighter being thrown (its bullet never reached him); v160 a piercing hit also brings the shield down to the health left, so the health bar shows it; v159 .props \"fuse <ms>\": the character's grenades (explosion exp_<internal>Grenade) go off that long after they appear, hit or not; .props \"pierce <projectile>\": that projectile's damage goes to health, the shield untouched (Punisher's Deagle); v158 the super throw's own gun shot always launches PLAYER field 93 (pick 3): the super throw state does not read the clip's pick, so it kept the gun's 86; v157 the super throw's own gun (marker 5) may launch its own projectile (Punisher's Deagle: pick 4 = PLAYER field 93) and its bullet costs no energy beyond the move's; v156 .props \"nowallup\": the character runs along walls but not straight up them (Punisher); v155 .props \"strap <bone> <low bone> <top xyz> <bottom xyz>\": a holstered prop hangs from its top point on its anchor and its bottom point follows the low bone, so a bat on the back stays on the back when he bends; .gunprop \"also <motion id>\": the super throw's own gun is also in the hand for that move (Punisher's get-up power move, 54), and its shot fires whatever the gun's cooldown; v154 .gunprop \"bone <n> <bind x y z>\": the super throw's own gun rides that bone instead of 39, so Daredevil's club bone keeps its hit volume (Punisher's powered combo hits again); v153 .props: up to 8 lines, a bone may have several (one per move it is held in), the first line's holster otherwise (Punisher's knife for the powered combo); v152 mods\\characters\\<internal>.props: a prop bone in a hand for one move and holstered on another bone otherwise (Punisher's bat on his back, in the hand for the super stomp); v151 a gun with .burst \"cutscene 1\" is in the hand while a cutscene plays; v150 the super throw's own gun rides the hand the .gunprop names (\"hand 47\" = the left); v149 the super throw's own gun rides the hand, which the throw aims; v148 the super throw's own gun aimed level in the throw and kept in the right thigh holster (.gunprop); v147 the super throw's own gun (.burst superthrow 2, bone 39) in the hand for the throw, the gun holstered; v146 a grenade prop (.burst grenade <bone>) shows only in the far super attack until thrown; v145 a gun the super throw shoots is drawn through it (.burst superthrow 1); v144 a gun's reload: after a burst the reload (action5) plays on the upper body, the gun held; v143 burst guns: mods\\characters\\<internal>.burst fires several bullets in a fan per shot, then a cooldown; v142 a gun's bullets fly straight out along the aim, not turned to the opponent; v141 the gun keeps its draw progress: only fighters with a gun hold a gun slot, stage objects no longer push them out; v140 a stage brings its own HUD overlay pictures: mods\\Stages\\<stage>_overlayENG.xsh is joined into mods\\HUD\\hudENG.2.xsh at every start; v139 the chair kit's data is built into the engine; v138 the chair kick hits as one powered strike of its user and does not start on a blocking opponent; v137 chair speeds from mods\\turlin_chairkit.txt, the throw and kick at 1.7x; v136 the chair kit reads its data file, one model per chair; v135 the chair kit: any fighter picks a chair up with 2K17's animation, holds it in 2K17's stance, uses it again and again; the throw and kick at 2x; v134 the hand-weapon chair is a parking-meter-style object; v133 a ray hit with no shape no longer crashes; v132 the weapon chair is broken loose 90 frames in, not by the clock; v131 the chair move holds both fighters in it, the chair is a hand weapon; v130 the chair throw and kick: left bumper while a non-brute carries the steel chair; v129 climbable cage walls; v128 the ropes also stop a fighter coming in; v127 rope drawing logged, ropes hold past the platform edge; v126 the ring ropes stretch further; v125 the ring ropes bend and stretch; v124 the ring ropes hold and give once the cage is down; v123 the fallen cage walls lose their collision; v122 the wrestling cage collapses after 10 hits; v121 own light per character from mods\\turlin_char_light.txt, Doc Ock brighter everywhere; v120 fighter light: the PymTech Lab places keep their key in the slot a fighter really uses; v119 light probe: which lighting path each object takes and the lights it gets; v118 a fighter handed to the CPU plays on hard; v117 CPU vs CPU: click both sticks in a match; v116 objects whose light-map lookup fails take the stage's main light set, not the game's all-black default; v115 STEEL FISTS v115: blocked strikes count too; v114: the gloves come on burning, the first 4 strikes explode, they fall off after 8; v113: the car tears in two in his hands during the rip, bigger gloves, hits counted; v112 STEEL FISTS: left bumper while a brute carries = Hulk UD's car rip, then UD's car gloves on the fists: double damage, crumble after 8 hits; v111 STEEL FISTS step 2: the car breaks the game's way and its two side pieces ride on the fists for 25 s; v110 steel fists research: every break and piece spawn logged with its arguments; v109 STEEL FISTS step 1c: the car released the way the game drops things (dynamic again, off the held layer) before it crunches; v108 STEEL FISTS step 1b: the car is properly dropped (the game's drop) before it crunches; v107 STEEL FISTS step 1: left bumper while a brute carries = the carry ends (state 2) and the car crunches; v106 steel fists research 6: held = carried in front (within 4 m, pick-up finished), not overhead; v105 steel fists research 5: let-go test only on the pad's left bumper while an object is held overhead - v104's froze the pick-up; v104 steel fists research 4: the pad read straight from XInput, left bumper while holding = let-go test, not on the throw / pick-up buttons; v103 steel fists research 3: holding = the picked-up object near and above the brute, watched 4 s; v102 steel fists research 2: pad directions not logged, 40 lines a button, let-go test on any button 4-15 while a brute carries; v101 small light sources: stage objects named turlight_<kind>_ get a small steady dynamic light; v100 steel fists research: every button press logged, what a brute carries, let-go test from mods\\turlin_glove_button.txt; v99 material files made safe at start: CRLF line ends, lines over 500 characters cut; v98 every stage's light sets rebalanced at load: one key, softer fills, no colour wash; v97 place light: one near-white key + fill in the place's own colours, no colour glaze; v96 stage effect markers: flames with a flickering light and a moving projected light; fighter light per place on the PymTech Lab; v94/v95 shadow cap removed; v93 HUD flare 11 put back; v92 big drawn batches logged; v91 no warp home after a new round; camera memory search only after a trip; v90 tunnel places cycle: all visited before any repeats; v89 camera cut only on the PymTech Lab; v88 camera cut: copies of the camera outside it moved too; v87 known fall-height fields moved on every trip down; v86 electricity on the time machine; v85 typed tunnel cards; v84 warp 3 s after the trigger; v83 tunnel cards as HUD overlays; camera cut at the camera draw; v81 camera cut inside the camera update; camera watch log; old camera shifting off; no screen hold; camera owner search widened; camera CUT: the camera that owns the drawn view; camera copies moved with their neighbourhood again; screen held white until the camera arrives; places by camera height; no fall death after a trip down; rematch clock reset; stage objects listed again for each match; places drawn only where you are; the tunnel's on-screen words; frame-rate log with the slowest world batches; hover objects; the tunnel, instant both ways, nobody falls out; with a screen flash; size objects with bursts; debris stays; linked breakables; shattering breakables; flipbook materials; debris spawners may opt out of the shared 2 s cooldown; self-contained characters joined at start; select screens filled at start; see-through Z; stage materials; stage slots read at start; everything unlocked; near plane 0.5 m on big levels; portals pass; culling 500 m)\r\n");
    z_init(ctx, base);
    gun_init();
    laser_init();
    shield_init();
    health_init();
    imp_init();
    stage_init(ctx, base);
    stage_overlays();
    Entry* e = g_e;
    int count = read_roster(e);
    g_count = count;
    props_init(count);
    select_init(e, count);
    if (count == 0) { flush_log(); return; }
    uint32_t T = 19u + (uint32_t)count;
    uint32_t tbl = (T * REC + 15u) & ~15u;
    uint32_t p = guest_malloc(ctx, base, 2u * tbl + 4u * T + 16u);
    if (!p) { logs("guest malloc failed: retail roster\r\n"); flush_log(); return; }
    uint32_t norm = (p + 15u) & ~15u, alt = norm + tbl, ord = alt + tbl;
    for (uint32_t i = 0; i < 19u; i++) {
        for (uint32_t k = 0; k < REC; k++) {
            X86_MEM8(norm + i * REC + k) = X86_MEM8(NORM + i * REC + k);
            X86_MEM8(alt + i * REC + k) = X86_MEM8(ALT + i * REC + k);
        }
        X86_MEM32(ord + 4u * i) = X86_MEM32(ORD + 4u * i);
    }
    for (int c = 0; c < count; c++) {
        uint32_t idx = 19u + (uint32_t)c;
        for (int t = 0; t < 2; t++) {
            uint8_t* r = X86_PTR(uint8_t, (t ? alt : norm) + idx * REC);
            put_name(r, t ? "plr_alt" : "plr_", e[c].internal, t);
            for (int k = 0; k < 32; k++) r[32 + k] = (uint8_t)e[c].display[k];
            for (int k = 0; k < 6; k++) r[64 + k] = (uint8_t)(t ? e[c].alt[k] : e[c].stats[k]);
            r[70] = 1;  // unlocked
        }
        X86_MEM32(ord + 4u * idx) = idx;
    }
    R_NORM = norm; R_ALT = alt; R_ORD = ord; R_T = T; R_N18 = 18u + (uint32_t)count;
    logs("tables at "); logn(norm); logs(", records "); logn(T); logs("\r\n");
    flush_log();
}

// ---- own sound banks ----
// sub_000EF190 loads one sound bank per player (the bank its type ID names, which a new character shares with its base)
// through sub_000F2F90(name, 1), with esi at the player's 176-byte slot. A new character with mods\Sounds\SFX_<internal>.abk
// gets that bank instead, found by the slot's entity name ("plr_<internal>" or "plr_alt<Internal>", at +4 as on GameCube).
static int ieq(const char* a, const char* b) {
    for (;; a++, b++) {
        char x = *a, y = *b;
        if (x >= 'A' && x <= 'Z') x = (char)(x - 'A' + 'a');
        if (y >= 'A' && y <= 'Z') y = (char)(y - 'A' + 'a');
        if (x != y) return 0;
        if (!x) return 1;
    }
}
static int g_sfx_logged = 0;
static void guest_str(X86Context& ctx, uint8_t* base, uint32_t at, char* out, int cap) {
    int n = 0;
    for (; n < cap - 1; n++) { char c = (char)X86_MEM8(at + (uint32_t)n); if (c < 32 || c > 126) break; out[n] = c; }
    out[n] = 0;
}
static int match(const char* name) {
    char a[40], b[40];
    for (int c = 0; c < g_count; c++) {
        put_name((uint8_t*)a, "plr_", g_e[c].internal, 0); a[31] = 0;
        put_name((uint8_t*)b, "plr_alt", g_e[c].internal, 1); b[31] = 0;
        if (ieq(name, a) || ieq(name, b)) return c;
    }
    return -1;
}
static void sfx_bank(X86Context& ctx, uint8_t* base) {
    uint32_t slot = ctx.esi, buf = X86_MEM32(ctx.esp + 4u);
    char name[40], bank[40];
    guest_str(ctx, base, slot + 4u, name, 32);
    guest_str(ctx, base, buf, bank, 32);
    int c = match(name);
    uint32_t ent = X86_MEM32(slot), found = 0;
    if (c < 0 && ent) {   // not at +4: look through the entity for the name (logged, so the place can be pinned down)
        for (uint32_t o = 0; o < 0x800u && c < 0; o += 4) {
            if (X86_MEM8(ent + o) != 'p' || X86_MEM8(ent + o + 1) != 'l' || X86_MEM8(ent + o + 2) != 'r' || X86_MEM8(ent + o + 3) != '_') continue;
            char t[40]; guest_str(ctx, base, ent + o, t, 32);
            c = match(t); found = o;
        }
    }
    int own = 0;
    if (c >= 0) {
        char rel[80] = "mods\\Sounds\\SFX_", p[700]; uint32_t n = slen(rel);
        for (int i = 0; g_e[c].internal[i] && n < 70; i++) rel[n++] = g_e[c].internal[i];
        rel[n] = 0;
        const char* tail = ".abk"; for (int i = 0; i < 5; i++) rel[n + i] = tail[i];
        path(p, rel);
        if (GetFileAttributesA(p) != 0xFFFFFFFFu) {
            const char* pre = "SFX_"; uint32_t k = 0;
            for (; pre[k]; k++) X86_MEM8(buf + k) = (uint8_t)pre[k];
            for (int i = 0; g_e[c].internal[i] && k < 31; i++) X86_MEM8(buf + k++) = (uint8_t)g_e[c].internal[i];
            X86_MEM8(buf + k) = 0;
            own = 1;
        }
    }
    if (g_sfx_logged < 24) {
        g_sfx_logged++;
        logs("sound bank: player slot "); logn(slot); logs(" \""); logs(name); logs("\" type "); logn(ent ? X86_MEM32(ent + 0x1BCu) : 0);
        logs(", "); logs(bank);
        if (c >= 0 && found) { logs(" (name at entity+"); logn(found); logs(")"); }
        if (c >= 0) { logs(own ? " -> SFX_" : " (no mods\\Sounds\\SFX_"); logs(g_e[c].internal); if (!own) logs(".abk: base bank kept)"); }
        logs("\r\n");
        flush_log();
    }
}
static uint8_t* g_gb = 0;   // guest memory base, captured at each hook entry (v34)
X86_FUNC(sub_000F2F90) { g_gb = base;
    if (!g_voxed) { char bank[40]; guest_str(ctx, base, X86_MEM32(ctx.esp + 4u), bank, 32); if (ieq(bank, "SFX_FE")) vox_boot(); }
    if (g_count && X86_MEM32(ctx.esp) == 0xEF4AEu) sfx_bank(ctx, base);
    __imp__sub_000F2F90(ctx, base);
}

// ---- mirrored skip (GameCube MIRROR_SKIP, fn_8019DB24) ----
// sub_0020CA00 sets an animation's time ([anim+4]); the motion is [anim+0x1C], its events ([motion+0x3C] of them at [motion+0x40],
// 12 bytes: frame float, type u16 at +4). Setting the time forward to exactly the frame of an event 0x7E sets it that far again past
// it: a hit's skip to the turn (event 0x53, beside the 0x7E in ImperfectLab's long baton throw) mirrors, so the baton comes back
// from where it hit.
X86_FUNC(sub_0020CA00) { g_gb = base;
    uint32_t anim = ctx.ecx, motion = X86_MEM32(anim + 0x1Cu);
    if (motion) {
        float t = X86_MEMF32(ctx.esp + 4u), cur = X86_MEMF32(anim + 4u);
        if (t > cur) {
            uint32_t n = X86_MEM32(motion + 0x3Cu), ev = X86_MEM32(motion + 0x40u);
            for (uint32_t i = 0; i < n; i++, ev += 12u)
                if (X86_MEM16(ev + 4u) == 0x7Eu && X86_MEMF32(ev) == t) { X86_MEMF32(ctx.esp + 4u) = t + (t - cur); break; }
        }
    }
    __imp__sub_0020CA00(ctx, base);
}

// ---- Z-button actions (GameCube zactions.s), on the right bumper ----
// Bindings: 18 records of 0x50 bytes from 0x4843BC ({steps, 4 x {min, max, type, button}, timeout, action @0x48, name @0x4C}), count
// at 0x4843B8; a copy of Block on game button 3 (the right bumper, which nothing uses) sets logical action 19 (as GameCube's Z).
// Human input (sub_000DB6E0, vtable slot 6): +0x18 this frame's 26 actions, +0x1C the last frame's, +0x5C4 its owner; owner+0xF4 = the actor.
// Actor (GameCube offset + 0x10 from 0x1BC on, checked against each Xbox use): +0x1CC model, +0x314 flags (0x100 down/out,
// 0x1001000 endless energy), +0x318 lift bits 0x30, +0x334 energy, +0x338 full energy, +0x3DC energy regained a second,
// +0x184/+0x188 tuning (value of field f = *[[t+0x24] + (9f + variant)*4 + 8]), +0x54 radius, +0x5C height, +0x90 world matrix.
// Model: +4 flags (0x200 fading), +0x48 alpha, +0x10..+0x1C four children (sub_00209FA0, the fade). Clock: [0x49E924] ms, [0x49E930] dt.
// mods\characters\zbutton.txt (from ImperfectLab): one line per character, tab separated: internal name, seconds a full bar lasts
// (0 drains nothing), flags (as GameCube's table: 1 keeps regen, 2 undetected, 4 untouchable, 8 costume, 16 stats, 32 size,
// 64 bullet time, 256 run/sprint), visible, damage 1-5, taken, lift bits, run, sprint, size, world speed (-1 keeps the game's).
static const uint32_t Z_BINDS = 0x4843BCu, Z_BINDN = 0x4843B8u, Z_REC = 0x50u, Z_BUTTON = 3u, Z_ACTION = 19u;
static const uint32_t CLOCK = 0x49E924u, DT = 0x49E930u;
static const uint32_t CUT_STARTED = 0x4DA29Cu, CUT_FINISHED = 0x4DA2A0u;
static int g_cut_seen = 0, g_cut_logged = 0;
static int gptr(uint32_t v);
struct ZEntry { char internal[32]; float seconds; uint32_t flags; float level; float visible, dmg[5], taken; int32_t lift; float run, sprint, size, slow; };
static ZEntry g_z[MAX_NEW]; static int g_zn = 0;
// {actor, stamp, entry, saved +0x318, swapped tuning slots and what they held}
struct ZSlot { uint32_t actor, stamp; int entry; uint32_t lift; uint32_t at[7], was[7]; int inv; uint32_t parts, nparts; uint32_t gmodel, gn, gi[16], go[16], gt[16]; };
static ZSlot g_slot[2];
// {actor, size now, target, change a second, saved radius, saved height}
struct ZSize { uint32_t actor; float now, target, rate, radius, height; };
static ZSize g_size[2];
static uint32_t g_zmem = 0;   // guest: 2 x 7 floats (the slots' tuning values), then a 64-byte matrix
static const uint32_t STAT_FIELDS[7] = { 22, 23, 24, 25, 26, 104, 157 };

static int parse_num(const char*& s, float* out) {
    int neg = 0, any = 0; float v = 0, k = 0.1f;
    if (*s == '-') { neg = 1; s++; }
    while (*s >= '0' && *s <= '9') { v = v * 10 + (float)(*s++ - '0'); any = 1; }
    if (*s == '.') { s++; while (*s >= '0' && *s <= '9') { v += (float)(*s++ - '0') * k; k *= 0.1f; any = 1; } }
    *out = neg ? -v : v;
    return any;
}
static void z_init(X86Context& ctx, uint8_t* base) {
    g_zmem = guest_malloc(ctx, base, 256u);      // v53: always (a stage's size objects use the size draw without a Z table)
    if (g_zmem) {
        g_zmem = (g_zmem + 15u) & ~15u;
        const char* a = "pymGrowFX"; const char* b = "pymShrinkFX";      // v54: the bursts' names, for the effect start
        for (uint32_t i = 0; i < 16u; i++) { X86_MEM8(g_zmem + 0xC0u + i) = 0; X86_MEM8(g_zmem + 0xD0u + i) = 0; }
        { const char* c = "pymTunnelFX"; for (uint32_t i = 0; i < 16u; i++) X86_MEM8(g_zmem + 0xE0u + i) = 0; for (uint32_t i = 0; c[i]; i++) X86_MEM8(g_zmem + 0xE0u + i) = (uint8_t)c[i]; }
        for (uint32_t i = 0; a[i]; i++) X86_MEM8(g_zmem + 0xC0u + i) = (uint8_t)a[i];
        for (uint32_t i = 0; b[i]; i++) X86_MEM8(g_zmem + 0xD0u + i) = (uint8_t)b[i];
    }
    char p[700]; path(p, "mods\\characters\\zbutton.txt");
    void* h = CreateFileA(p, 0x80000000u, 1, 0, 3, 0x80, 0);
    if (h == (void*)~(uintptr_t)0) return;
    static char buf[8192]; uint32_t got = 0;
    ReadFile(h, buf, sizeof(buf) - 1, &got, 0); CloseHandle(h); buf[got] = 0;
    const char* s = buf;
    while (*s && g_zn < MAX_NEW) {
        if (*s == '#' || *s == '\r' || *s == '\n') { while (*s && *s != '\n') s++; if (*s) s++; continue; }
        ZEntry& z = g_z[g_zn]; float v[14]; int ok = field(s, z.internal);
        for (int i = 0; i < 14 && ok; i++) { ok = *s == '\t'; if (ok) { s++; ok = parse_num(s, &v[i]); } }
        if (ok) {
            z.seconds = v[0]; z.flags = (uint32_t)v[1]; z.level = v[2]; z.visible = v[2] < 1.f ? 0.f : 1.f;   // see fade() and ghost()
            for (int i = 0; i < 5; i++) z.dmg[i] = v[3 + i];
            z.taken = v[8]; z.lift = (int32_t)v[9]; z.run = v[10]; z.sprint = v[11]; z.size = v[12]; z.slow = v[13];
            logs("Z button: "); logs(z.internal); logs(" flags "); logn(z.flags); logs("\r\n");
            g_zn++;
        } else logs("skipped a malformed zbutton.txt line\r\n");
        while (*s && *s != '\n') s++; if (*s) s++;
    }
    if (!g_zn) return;
    logs("Z button: the right bumper (read straight from the controller)\r\n");
}

// The entry for an actor: its entity name ("plr_<internal>" or "plr_alt<Internal>") is somewhere in it; cached per actor.
static uint32_t g_name_actor[4], g_name_off[4]; static int g_name_entry[4], g_name_next = 0, g_name_logged = 0;
static int zmatch(const char* name) {
    char a[40], b[40];
    for (int c = 0; c < g_zn; c++) {
        put_name((uint8_t*)a, "plr_", g_z[c].internal, 0); a[31] = 0;
        put_name((uint8_t*)b, "plr_alt", g_z[c].internal, 1); b[31] = 0;
        if (ieq(name, a) || ieq(name, b)) return c;
    }
    return -1;
}
static int z_entry(X86Context& ctx, uint8_t* base, uint32_t actor) {
    char t[40];
    for (int i = 0; i < 4; i++) if (g_name_actor[i] == actor) {
        if (g_name_entry[i] < 0) return -1;
        guest_str(ctx, base, actor + g_name_off[i], t, 32);
        if (zmatch(t) == g_name_entry[i]) return g_name_entry[i];
        g_name_actor[i] = 0;
    }
    int c = -1; uint32_t o = 0;
    for (; o < 0x800u; o += 4) {
        if (X86_MEM8(actor + o) != 'p' || X86_MEM8(actor + o + 1) != 'l' || X86_MEM8(actor + o + 2) != 'r' || X86_MEM8(actor + o + 3) != '_') continue;
        guest_str(ctx, base, actor + o, t, 32);
        c = zmatch(t);
        if (c >= 0 || g_name_logged < 8) {
            g_name_logged++; logs("Z button: actor "); logn(actor); logs(" is \""); logs(t); logs("\" (at +"); logn(o); logs(c >= 0 ? "), has Z\r\n" : ")\r\n"); flush_log();
        }
        break;
    }
    int i = g_name_next++ & 3;
    g_name_actor[i] = actor; g_name_off[i] = o; g_name_entry[i] = c;
    return c;
}

static int live(X86Context& ctx, uint8_t* base, const ZSlot& s) { return s.actor && X86_MEM32(CLOCK) - s.stamp < 250u; }
// The slot of a live Z actor that has one of these flags, else null.
static ZSlot* z_live(X86Context& ctx, uint8_t* base, uint32_t actor, uint32_t flags) {
    if (!actor) return 0;
    for (int i = 0; i < 2; i++) if (g_slot[i].actor == actor && live(ctx, base, g_slot[i]) && (g_z[g_slot[i].entry].flags & flags)) return &g_slot[i];
    return 0;
}

// The fade: the model's alpha (+0x48) and its children's, at once. The port's graphics layer draws a part alpha as solid (the game's
// translucent branch runs, nothing shows), so a Z's visibility below 1 is 0 on the PC port (z_init): fully invisible, which the
// renderer honours by skipping the draw (sub_001DA350: alpha 0 draws nothing).
static void fade(X86Context& ctx, uint8_t* base, uint32_t actor, float alpha) {
    uint32_t m = X86_MEM32(actor + 0x1CCu);
    if (!m) return;
    X86_MEMF32(m + 0x48u) = alpha;
    for (uint32_t k = 0; k < 4; k++) { uint32_t c = X86_MEM32(m + 0x10u + 4u * k); if (c) X86_MEMF32(c + 0x48u) = alpha; }
    X86_MEM32(m + 4u) &= ~0x200u;
}

// Stats: the tuning slots of the Z values point at the slot's own floats while Z is on (inlined reads see them too).
static void stats(X86Context& ctx, uint8_t* base, ZSlot& s, int on) {
    ZEntry& z = g_z[s.entry];
    if (on) {
        uint32_t t = X86_MEM32(s.actor + 0x184u);
        if (!t || !g_zmem) return;
        uint32_t arr = X86_MEM32(t + 0x24u), var = X86_MEM32(s.actor + 0x188u), mine = g_zmem + (uint32_t)(&s - g_slot) * 28u;
        const float v[7] = { z.dmg[0], z.dmg[1], z.dmg[2], z.dmg[3], z.dmg[4], (z.flags & 256) ? z.run : -1.f, (z.flags & 256) ? z.sprint : -1.f };
        for (int i = 0; i < 7; i++) {
            if (v[i] < 0) continue;
            uint32_t at = arr + (STAT_FIELDS[i] * 9u + var) * 4u + 8u;
            X86_MEMF32(mine + 4u * i) = v[i];
            s.at[i] = at; s.was[i] = X86_MEM32(at); X86_MEM32(at) = mine + 4u * i;
        }
    } else {
        uint32_t mine = g_zmem + (uint32_t)(&s - g_slot) * 28u;
        for (int i = 0; i < 7; i++) {
            if (s.at[i] && X86_MEM32(s.at[i]) == mine + 4u * i) X86_MEM32(s.at[i]) = s.was[i];
            s.at[i] = 0;
        }
    }
}

// Size: a record per resized actor; free once its actor lacks the radius it gave it (as after a match).
static ZSize* size_of(X86Context& ctx, uint8_t* base, uint32_t actor, int take) {
    ZSize* free_ = 0;
    for (int i = 0; i < 2; i++) {
        ZSize& r = g_size[i];
        if (r.actor && r.now * r.radius == X86_MEMF32(r.actor + 0x54u)) { if (r.actor == actor) return &r; }
        else free_ = &r;
    }
    if (!take || !free_) return 0;
    free_->actor = actor; free_->now = 1.f; free_->target = 1.f; free_->rate = 0.f;
    free_->radius = X86_MEMF32(actor + 0x54u); free_->height = X86_MEMF32(actor + 0x5Cu);
    return free_;
}
static void ease(X86Context& ctx, uint8_t* base, uint32_t actor) {
    ZSize* r = size_of(ctx, base, actor, 0);
    if (!r) return;
    float step = r->rate * X86_MEMF32(DT), d = r->target - r->now;
    r->now = (d > step) ? r->now + step : (d < -step) ? r->now - step : r->target;
    X86_MEMF32(actor + 0x54u) = r->radius * r->now;
    X86_MEMF32(actor + 0x5Cu) = r->height * r->now;
    if (r->now == 1.f && r->target == 1.f) r->actor = 0;
}
static void grow(X86Context& ctx, uint8_t* base, uint32_t actor, const ZEntry& z, int on) {
    ZSize* r = size_of(ctx, base, actor, on);
    if (!r) return;
    float to = on ? z.size : 1.f, d = to - 1.f;
    if (on) r->rate = (d < 0 ? -d : d) * 4.f;   // a quarter second
    r->target = to;
}

// Untouchable (GameCube: fn_80085F4C, is the actor invulnerable, asks the Z table): the actor's own invulnerable bit
// ([actor+0x314] bit 0, which the hit and grab code tests: 0x3059F, 0xC021D, 0xCBA57, 0xCEE2D) is held set while the Z is live,
// and cleared after only if the Z set it.
static void untouchable(X86Context& ctx, uint8_t* base, ZSlot& s, int on) {
    uint32_t f = X86_MEM32(s.actor + 0x314u);
    if (on) { if (!(f & 1u)) { X86_MEM32(s.actor + 0x314u) = f | 1u; s.inv = 1; } }
    else if (s.inv) { X86_MEM32(s.actor + 0x314u) = f & ~1u; s.inv = 0; }
}

// Costume (flag 8; GameCube zactions.s .costume): the model's data lists its parts (materials) at [data+0x88], null-terminated:
// n originals, their n Z twins (name + "_z") and n kept copies (name + "_zo"). Every drawn mesh points at an original part
// (instance+0xB4 list), so the swap writes each original's texture (+0x18; GameCube +0x14) from its twin (on) or kept copy (off).
// Part: +0x18 texture, +0x2C name (GameCube +0x28). Seen in the v22d model dump (2026-11-10).
// A twin's name is the original's with the tag put in after the character's name: name + "_z" + rest ("spzt_z", "spzt_z_2"), or for
// costume 2 name + "_altz" + rest ("spzt_altz"), as ImperfectLab writes them. suffix: "_z" or "_zo".
static int name_is(uint8_t* base, uint32_t part, uint32_t orig, const char* suffix) {
    char o[40], t[40]; int no = 0, nt = 0;
    for (; no < 32; no++) { o[no] = (char)X86_MEM8(orig + 0x2Cu + (uint32_t)no); if (!o[no]) break; }
    for (; nt < 32; nt++) { t[nt] = (char)X86_MEM8(part + 0x2Cu + (uint32_t)nt); if (!t[nt]) break; }
    if (no >= 32 || nt >= 32) return 0;
    for (int form = 0; form < 2; form++) {
        const char* x = suffix + form;                     // "_z" anywhere, or "z" right after "_alt"
        int nx = 0; while (x[nx]) nx++;
        if (nt != no + nx) continue;
        for (int p = 0; p <= no; p++) {
            if (form && !(p >= 4 && up(o[p - 4]) == '_' && up(o[p - 3]) == 'A' && up(o[p - 2]) == 'L' && up(o[p - 1]) == 'T')) continue;
            int ok = 1;
            for (int k = 0; k < nt && ok; k++) { char want = k < p ? o[k] : k < p + nx ? x[k - p] : o[k - nx]; if (up(want) != up(t[k])) ok = 0; }
            if (ok) return 1;
        }
    }
    return 0;
}
static int costume_parts(uint8_t* base, uint32_t list, uint32_t* n_out) {
    uint32_t c = 0;
    while (c < 96 && gptr(X86_MEM32(list + 4u * c))) c++;
    if (!c || c % 3u) return 0;
    uint32_t n = c / 3u;
    for (uint32_t j = 0; j < n; j++) {
        uint32_t o = X86_MEM32(list + 4u * j);
        if (!name_is(base, X86_MEM32(list + 4u * (j + n)), o, "_z") || !name_is(base, X86_MEM32(list + 4u * (j + 2u * n)), o, "_zo")) return 0;
    }
    *n_out = n;
    return 1;
}
static void costume_set(uint8_t* base, uint32_t list, uint32_t n, int on) {
    for (uint32_t j = 0; j < n; j++) {
        uint32_t o = X86_MEM32(list + 4u * j), from = X86_MEM32(list + 4u * (j + (on ? n : 2u * n)));
        X86_MEM32(o + 0x18u) = X86_MEM32(from + 0x18u);
    }
}
static int g_costume_logged = 0;
static void costume(X86Context& ctx, uint8_t* base, ZSlot& s, int on) {
    if (on) {
        s.parts = 0; s.nparts = 0;
        uint32_t m = X86_MEM32(s.actor + 0x1CCu), d = gptr(m) ? X86_MEM32(m) : 0, list = gptr(d) ? X86_MEM32(d + 0x88u) : 0, n = 0;
        if (!gptr(list) || !costume_parts(base, list, &n)) {
            if (g_costume_logged++ < 4) { logs("Z costume: no _z / _zo parts found on this model\r\n"); flush_log(); }
            return;
        }
        s.parts = list; s.nparts = n;
        costume_set(base, list, n, 1);
        if (g_costume_logged++ < 4) { logs("Z costume: on, "); logn(n); logs(" material(s) swapped\r\n"); flush_log(); }
    } else if (s.parts) {
        uint32_t n = 0;
        if (costume_parts(base, s.parts, &n) && n == s.nparts) costume_set(base, s.parts, n, 0);   // only if the model is still there
        s.parts = 0; s.nparts = 0;
    }
}
// The see-through look (v44): a lit character material ignores the model's alpha, but a `shader alpha` material blends by its
// texture's own alpha. ImperfectLab gives a faded character Z twins that are such "ghost" materials (name_z: shader alpha, a copy of
// the picture at the fade's level). While Z is on, this player's drawn-mesh material list (instance+0xB4) points at the twins
// instead of the originals: the instance's own list, so the other player's copy of the same character is not touched.
// Returns 0 when the model has no twins (an older export): the caller falls back to full invisibility.
static int ghost(X86Context& ctx, uint8_t* base, ZSlot& s, int on) {
    if (on) {
        uint32_t m = X86_MEM32(s.actor + 0x1CCu), d = gptr(m) ? X86_MEM32(m) : 0, list = gptr(d) ? X86_MEM32(d + 0x88u) : 0;
        if (s.gmodel && s.gmodel == m) return 1;            // already on
        s.gmodel = 0; s.gn = 0;
        uint32_t drawn = gptr(m) ? X86_MEM32(m + 0xB4u) : 0, c = 0;
        if (!gptr(list) || !gptr(drawn)) return 0;
        while (c < 96 && gptr(X86_MEM32(list + 4u * c))) c++;
        for (uint32_t j = 0; j < c; j++) if (X86_MEM32(list + 4u * j) == drawn) { drawn = m + 0xB4u; break; }   // the list sits in the instance itself
        for (uint32_t i = 0; i < 64u && s.gn < 16u; i++) {
            uint32_t v = X86_MEM32(drawn + 4u * i), j = 0, twin = 0;
            for (; j < c; j++) if (X86_MEM32(list + 4u * j) == v) break;
            if (j >= c) break;                              // past the end of the drawn-mesh list
            for (uint32_t k = 0; k < c && !twin; k++) { uint32_t q = X86_MEM32(list + 4u * k); if (q != v && name_is(base, q, v, "_z")) twin = q; }
            if (!twin) continue;
            X86_MEM32(drawn + 4u * i) = twin;
            s.gi[s.gn] = i; s.go[s.gn] = v; s.gt[s.gn] = twin; s.gn++;
        }
        if (!s.gn) return 0;
        s.gmodel = m;
        if (g_costume_logged++ < 4) { logs("Z ghost: on, "); logn(s.gn); logs(" drawn mesh(es) on see-through materials\r\n"); flush_log(); }
        return 1;
    }
    if (!s.gmodel) return 0;
    uint32_t m = s.gmodel;
    if (X86_MEM32(s.actor + 0x1CCu) == m && gptr(X86_MEM32(m + 0xB4u))) {   // only if the model is still there
        uint32_t drawn = X86_MEM32(m + 0xB4u);
        for (uint32_t k = 0; k < s.gn; k++) if (drawn == s.gt[k] || drawn == s.go[k]) { drawn = m + 0xB4u; break; }
        for (uint32_t k = 0; k < s.gn; k++) if (X86_MEM32(drawn + 4u * s.gi[k]) == s.gt[k]) X86_MEM32(drawn + 4u * s.gi[k]) = s.go[k];
    }
    s.gmodel = 0; s.gn = 0;
    return 1;
}
static void apply(X86Context& ctx, uint8_t* base, ZSlot& s, int on) {
    ZEntry& z = g_z[s.entry];
    if (z.flags & 4) { if (on) s.inv = 0; untouchable(ctx, base, s, on); }
    if (z.visible != 1.f) {
        int g = z.level > 0.f ? ghost(ctx, base, s, on) : 0;
        if (!g) fade(ctx, base, s.actor, on ? z.visible : 1.f);
    }
    if (z.flags & 16) {
        if (z.lift >= 0) X86_MEM32(s.actor + 0x318u) = (X86_MEM32(s.actor + 0x318u) & ~0x30u) | (on ? (uint32_t)z.lift : (s.lift & 0x30u));
        stats(ctx, base, s, on);
    }
    if (z.flags & 32) grow(ctx, base, s.actor, z, on);
    if ((z.flags & 8) && !s.gmodel) costume(ctx, base, s, on);
}

static float energy(X86Context& ctx, uint8_t* base, uint32_t a) { return X86_MEMF32(a + ((X86_MEM32(a + 0x314u) & 0x1000u) ? 0x338u : 0x334u)); }
// sub_000902C0 (the actor uses energy), without its out-of-energy sound
static int use_energy(X86Context& ctx, uint8_t* base, uint32_t a, float amount) {
    if (X86_MEM32(0x4EFE30u) || (X86_MEM32(a + 0x314u) & 0x1001000u) || amount <= 0.f) return 1;
    float e = X86_MEMF32(a + 0x334u);
    if (e < amount) return 0;
    X86_MEMF32(a + 0x334u) = e - amount;
    return 1;
}

static uint32_t g_btn_in[4], g_btn_was[4]; static int g_btn_next = 0;
// v45: the actors with a controller, as seen this frame, and the last actor "undetected" hid from the computer (see sub_0006FC40)
static uint32_t g_seen[4], g_seen_at[4], g_hid = 0; static int g_fallback_logged = 0;
static void seen(X86Context& ctx, uint8_t* base, uint32_t actor) {
    int k = -1, old = 0;
    for (int i = 0; i < 4; i++) { if (g_seen[i] == actor) k = i; if (g_seen_at[i] < g_seen_at[old]) old = i; }
    if (k < 0) { k = old; g_seen[k] = actor; }
    g_seen_at[k] = X86_MEM32(CLOCK);
}
static int seen_now(X86Context& ctx, uint8_t* base, uint32_t actor) {
    for (int i = 0; i < 4; i++) if (g_seen[i] == actor && X86_MEM32(CLOCK) - g_seen_at[i] < 250u) return 1;
    return 0;
}
static float g_now = 1.f;   // the world's speed in Bullet Time (eases toward the slowest live Bullet Time's)
static void z_update(X86Context& ctx, uint8_t* base, uint32_t input) {
    uint32_t owner = X86_MEM32(input + 0x5C4u), actor = owner ? X86_MEM32(owner + 0xF4u) : 0;
    if (!actor) return;
    seen(ctx, base, actor);
    // the right bumper's state in the input's button table ([input+0x5D0], 24 bytes per button: +0 held, +2 pressed), read directly:
    // a binding (a game action) for it made running characters stumble for a moment
    uint32_t tab = X86_MEM32(input + 0x5D0u), held = tab ? (X86_MEM8(tab + Z_BUTTON * 24u) | X86_MEM8(tab + Z_BUTTON * 24u + 2u)) : 0, was = 0;
    {
        int k = -1;
        for (int i = 0; i < 4; i++) if (g_btn_in[i] == input) k = i;
        if (k < 0) { k = g_btn_next++ & 3; g_btn_in[k] = input; g_btn_was[k] = 1; }   // a new input: wait for a fresh press
        was = g_btn_was[k]; g_btn_was[k] = held;
    }
    // Cutscene release (GameCube cut_ease): while a cutscene plays Z counts as let go, so no action starts and a held one ends as on
    // a release. The cut player (global 0x4DA200, GameCube lbl_805432E0) has +0x9C 1 from a start to a stop and +0xA0 1 once it
    // finished or stopped; one plays while +0x9C > +0xA0 (0x48B10, the game's "cutscene done", is the opposite).
    g_cut_seen = X86_MEM32(CUT_STARTED) > X86_MEM32(CUT_FINISHED);
    if (g_cut_seen) held = 0;
    for (int i = 0; i < 2; i++)   // a slot whose match ended with Z held: give its tuning slots back
        if (g_slot[i].actor && !live(ctx, base, g_slot[i])) { stats(ctx, base, g_slot[i], 0); ghost(ctx, base, g_slot[i], 0); costume(ctx, base, g_slot[i], 0); g_slot[i].actor = 0; }
    ease(ctx, base, actor);
    ZSlot* s = 0;
    for (int i = 0; i < 2; i++) if (g_slot[i].actor == actor) s = &g_slot[i];
    if (!s) {
        if (!held || was || (X86_MEM32(actor + 0x314u) & 0x100u)) return;
        int e = z_entry(ctx, base, actor);
        if (e < 0) return;
        if (g_z[e].seconds != 0.f && energy(ctx, base, actor) <= 0.f) return;
        for (int i = 0; i < 2 && !s; i++) if (!g_slot[i].actor) s = &g_slot[i];
        if (!s) return;
        s->actor = actor; s->entry = e; s->lift = X86_MEM32(actor + 0x318u);
        s->stamp = X86_MEM32(CLOCK);
        apply(ctx, base, *s, 1);
        logs("Z button: on for "); logs(g_z[e].internal); logs("\r\n"); flush_log();
        return;
    }
    int keep = held && !(X86_MEM32(actor + 0x314u) & 0x100u);
    ZEntry& z = g_z[s->entry];
    if (keep && z.seconds != 0.f) {
        float dt = X86_MEMF32(DT);
        if ((z.flags & 64) && g_now != 1.f) dt /= g_now;   // in Bullet Time the bar drains in real time (the clock is slowed)
        float amount = X86_MEMF32(actor + 0x338u) * dt / z.seconds;
        if (!(z.flags & 1)) amount += X86_MEMF32(actor + 0x3DCu) * dt;
        keep = use_energy(ctx, base, actor, amount);
    }
    if (keep) {
        s->stamp = X86_MEM32(CLOCK);
        if (z.visible != 1.f && !s->gmodel) fade(ctx, base, actor, z.visible);   // every frame: the game resets the alpha (not for a ghost)
        if (z.flags & 4) untouchable(ctx, base, *s, 1);   // and may clear the invulnerable bit (getting up etc.)
        return;
    }
    if (g_cut_seen && g_cut_logged < 4) { g_cut_logged++; logs("Z button: let go for a cutscene\r\n"); flush_log(); }
    apply(ctx, base, *s, 0);
    s->actor = 0;
}
// Runs fn with the frame's dt as real time (dt / now), for an actor in Bullet Time (GameCube own_slot, own_logic, own_pose).
static void own(X86Context& ctx, uint8_t* base, uint32_t actor, X86Func* fn) {
    if (g_now == 1.f || !z_live(ctx, base, actor, 64)) { fn(ctx, base); return; }
    uint32_t ms = X86_MEM32(CLOCK + 8u); float dt = X86_MEMF32(DT), fps = X86_MEMF32(DT + 4u);
    float real = dt / g_now;
    X86_MEMF32(DT) = real; X86_MEMF32(DT + 4u) = fps * g_now; X86_MEM32(CLOCK + 8u) = (uint32_t)(int32_t)(real * 1000.f);
    fn(ctx, base);
    X86_MEM32(CLOCK + 8u) = ms; X86_MEMF32(DT) = dt; X86_MEMF32(DT + 4u) = fps;
}
// ---- diagnostic (v22d): the layout of a player's model, for the costume change ----
static void logx(uint32_t v) { char b[11]; b[0] = '0'; b[1] = 'x'; for (int i = 0; i < 8; i++) { uint32_t d = (v >> (28 - 4 * i)) & 15; b[2 + i] = (char)(d < 10 ? '0' + d : 'A' + d - 10); } b[10] = 0; logs(b); }
// v34: with the bigger heap, objects live above 64 MB. Accept any guest address whose host page is committed and readable
// (checked with VirtualQuery, cached per region), so garbage values still fail without touching unmapped memory.
static uint32_t g_reg_lo[16], g_reg_hi[16]; static int g_reg_n = 0, g_reg_next = 0;
struct MemInfo { void* base; void* abase; uint32_t aprot; uint16_t part; uint16_t pad; unsigned long long size; uint32_t state, prot, type, pad2; };
static int gptr(uint32_t v) {
    if (v < 0x10000u || (v & 3u)) return 0;
    if (v < 0x04000000u) return 1;
    if (!g_gb || (v >= 0x90000000u && v < 0xF0000000u)) return 0;
    for (int i = 0; i < g_reg_n; i++) if (v >= g_reg_lo[i] && v < g_reg_hi[i]) return 1;
    MemInfo mi;
    if (!VirtualQuery(g_gb + v, &mi, sizeof mi) || mi.state != 0x1000u || (mi.prot & 0x101u) || !mi.prot) return 0;
    uint64_t lo = (uint64_t)((uint8_t*)mi.base - g_gb), hi = lo + mi.size;
    if (lo < 0x90000000ull && hi > 0x90000000ull) hi = 0x90000000ull;
    if (hi > 0x100000000ull) hi = 0x100000000ull;
    int k = g_reg_n < 16 ? g_reg_n++ : (g_reg_next++ & 15);
    g_reg_lo[k] = (uint32_t)lo; g_reg_hi[k] = (uint32_t)hi;
    return 1;
}
static void logstr(uint8_t* base, uint32_t at) {   // a printable string at `at`, if there is one
    char t[40]; int n = 0;
    for (; n < 36; n++) { uint8_t c = X86_MEM8(at + (uint32_t)n); if (c < 32 || c > 126) break; t[n] = (char)c; }
    t[n] = 0; if (n >= 3 && X86_MEM8(at + (uint32_t)n) == 0) { logs(" \""); logs(t); logs("\""); }
}
static void dumpw(uint8_t* base, const char* tag, uint32_t at, int words) {
    logs(tag); logs(" @"); logx(at); logs(":");
    for (int i = 0; i < words; i++) { if (i % 8 == 0) { logs("\r\n  +"); logx((uint32_t)i * 4u); logs(" "); } logs(" "); logx(X86_MEM32(at + 4u * (uint32_t)i)); }
    logs("\r\n");
}
static void dump_tree(uint8_t* base, const char* tag, uint32_t at, int words) {
    dumpw(base, tag, at, words);
    for (int i = 0; i < words; i++) {
        uint32_t p = X86_MEM32(at + 4u * (uint32_t)i);
        if (!gptr(p)) continue;
        logs("  ["); logx((uint32_t)i * 4u); logs("] -> "); logx(p); logstr(base, p); logs(" :");
        for (int k = 0; k < 8; k++) { uint32_t q = X86_MEM32(p + 4u * (uint32_t)k); logs(" "); logx(q); }
        logs("\r\n");
        for (int k = 0; k < 6; k++) {
            uint32_t q = X86_MEM32(p + 4u * (uint32_t)k);
            if (!gptr(q)) continue;
            logs("      ."); logn((uint32_t)k); logs(" -> "); logx(q); logstr(base, q); logs(" :");
            for (int j = 0; j < 16; j++) { uint32_t r = X86_MEM32(q + 4u * (uint32_t)j); logs(" "); logx(r); }
            for (int j = 0; j < 0x60; j += 4) { uint8_t c = X86_MEM8(q + (uint32_t)j); if (c >= 'A' && c <= 'z') { logs(" @"); logn((uint32_t)j); logstr(base, q + (uint32_t)j); } }
            logs("\r\n");
        }
    }
}
static uint32_t g_diag_actor[2] = { 0, 0 }; static uint32_t g_diag_seen[2] = { 0, 0 };
static void diag(uint8_t* base, uint32_t actor) {
    if (!actor) return;
    int k = -1;
    for (int i = 0; i < 2; i++) if (g_diag_actor[i] == actor) k = i;
    if (k < 0) { for (int i = 0; i < 2 && k < 0; i++) if (!g_diag_actor[i]) { k = i; g_diag_actor[i] = actor; } }
    if (k < 0 || ++g_diag_seen[k] != 300) return;   // five seconds into the match
    uint32_t m = X86_MEM32(actor + 0x1CCu);
    logs("MODEL actor "); logx(actor); logstr(base, actor + 212u); logs(" model "); logx(m); logs("\r\n");
    if (!gptr(m)) { flush_log(); return; }
    dump_tree(base, "instance", m, 64);
    uint32_t d = X86_MEM32(m);
    if (gptr(d)) dump_tree(base, "data", d, 48);
    flush_log();
}
// ---- v100: STEEL FISTS research (Hulk: Ultimate Destruction's car gloves; Alex 2026-11-19 "I want to start on the steel fists") ----
// 1. Every press in a human input's button table ([input+0x5D0], 24 bytes a button: +0 held, +2 pressed) is logged with the
//    button's number, so the left bumper's number can be read from logs\roster.log (the right bumper is 3, the Z button).
// 2. What a character carries: brain = the input's owner [input+0x5C4] (+0xF4 actor, +0xF8 the carried thing's handle); the
//    actor's body type is actor+0x210 (2 = brute). Each pick-up and let-go is logged with the object, its weight flags (+672),
//    its body position ([[obj+408]+80]+96) and the names found in it.
// 3. mods\turlin_glove_button.txt holding a button number: pressing that button while a BRUTE carries something calls the
//    game's own let-go (sub_000D8840) and follows the object for 3 s (logged every 0.25 s) - does it stay in the hands, drop,
//    or vanish? That decides how the gloves are made.
static uint32_t gcall(X86Context& ctx, uint8_t* base, X86Func* fn, uint32_t target, uint32_t self, const uint32_t* a, int n, float* f = 0);
static const uint32_t GL_NBTN = 24u;
static uint32_t g_gl_in[4], g_gl_held[4], g_gl_carry[4], g_gl_next = 0, g_gl_logs = 0, g_gl_follow = 0, g_gl_fobj = 0, g_gl_until = 0, g_gl_tick = 0;
static int g_gl_button = -2; static uint32_t g_gl_cnt[16];
static void gl_names(uint8_t* base, uint32_t at, uint32_t bytes) {   // up to 3 printable names inside an object
    int found = 0;
    for (uint32_t o = 0; o + 5 < bytes && found < 3; o++) {
        uint8_t c = X86_MEM8(at + o);
        if (!((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z'))) continue;
        uint32_t n = 0; while (n < 40) { uint8_t d = X86_MEM8(at + o + n); if (d < 32 || d > 126) break; n++; }
        if (n >= 5 && X86_MEM8(at + o + n) == 0) { logs(" \""); for (uint32_t k = 0; k < n; k++) { char t[2] = { (char)X86_MEM8(at + o + k), 0 }; logs(t); } logs("\""); found++; o += n; }
    }
}
static void gl_where(uint8_t* base, uint32_t obj) {
    uint32_t b = gptr(obj) ? X86_MEM32(obj + 408u) : 0, r = gptr(b) ? X86_MEM32(b + 80u) : 0;
    if (!gptr(r)) { logs(" (no body)"); return; }
    char t[64]; float x = X86_MEMF32(r + 96u), y = X86_MEMF32(r + 100u), z = X86_MEMF32(r + 104u);
    int n = 0; float v[3] = { x, y, z }; t[n++] = ' '; t[n++] = '(';
    for (int i = 0; i < 3; i++) { int q = (int)(v[i] * 100.f); if (q < 0) { t[n++] = '-'; q = -q; } char d[12]; int m = 0; do { d[m++] = (char)('0' + q % 10); q /= 10; } while (q || m < 3); while (m > 2) t[n++] = d[--m]; t[n++] = '.'; t[n++] = d[1]; t[n++] = d[0]; t[n++] = i < 2 ? ',' : ')'; if (i < 2) t[n++] = ' '; }
    t[n] = 0; logs(t);
}
// v103: a body's position ([[x+0x198]+0x50]+0x60, the same chain for objects and actors); false when it has none.
static bool gl_pos(uint8_t* base, uint32_t x, float* v) {
    uint32_t b = gptr(x) ? X86_MEM32(x + 408u) : 0, r = gptr(b) ? X86_MEM32(b + 80u) : 0;
    if (!gptr(r)) return false;
    v[0] = X86_MEMF32(r + 96u); v[1] = X86_MEMF32(r + 100u); v[2] = X86_MEMF32(r + 104u); return true;
}
static void gl_logf(float f) { int q = (int)(f * 100.f); if (q < 0) { logs("-"); q = -q; } logn((uint32_t)(q / 100)); logs("."); uint32_t c = (uint32_t)(q % 100); if (c < 10) logs("0"); logn(c); }
static uint32_t g_gl_last[4], g_gl_lastobj[4], g_gl_lastt[4], g_gl_watch[4];
// v104: the pad read straight from XInput (the left bumper may not be in the game's button table at all: v103's run had no press of
// any game button while the Thing held the car and Alex pressed the left bumper - "Nothing happened"). wButtons: 0x0100 LB, 0x0200 RB.
struct GlXPad { uint32_t packet; uint16_t buttons; uint8_t lt, rt; int16_t lx, ly, rx, ry; };
typedef uint32_t (__stdcall* GlXGet)(uint32_t, GlXPad*);
static GlXGet g_xget = 0; static int g_xtry = 0; static uint16_t g_xprev = 0; static uint32_t g_xclock = 0, g_xlogs = 0;
// v190: the keyboard's left bumper too: settings.toml "keys" (the port's PC Settings order, 14th = White / LB), while the game has focus
typedef short (__stdcall* GlKey)(int); typedef void* (__stdcall* GlFg)(); typedef uint32_t (__stdcall* GlWinPid)(void*, uint32_t*); typedef uint32_t (__stdcall* GlPid)();
static GlKey g_kkey = 0; static GlFg g_kfg = 0; static GlWinPid g_kwpid = 0; static uint32_t g_kpid = 0; static int g_klb = 0;
static bool kb_at(const char* q, const char* w) { while (*w) if (*q++ != *w++) return false; return true; }
static void gl_kb_init() {
    static uint8_t b[8192]; char p[700]; path(p, "settings.toml"); uint32_t n = read_file(p, b, sizeof(b) - 1);
    if (n == ~0u) return; b[n] = 0;
    int player = 1; const char* t = (const char*)b;
    for (const char* q = t; *q; q++) if ((q == t || q[-1] == '\n') && kb_at(q, "keyboard_player")) { while (*q && *q != '=' && *q != '\n') q++; if (*q == '=') { q++; while (*q == ' ') q++; player = *q - '0'; } break; }
    if (player <= 0) return;
    for (const char* q = t; *q; q++) if ((q == t || q[-1] == '\n') && kb_at(q, "keys") && (q[4] == ' ' || q[4] == '=')) {
        while (*q && *q != '[' && *q != '\n') q++; if (*q != '[') break; q++;
        for (int i = 0; i < 14; i++) { while (*q == ' ') q++; int v = 0; while (*q >= '0' && *q <= '9') v = v * 10 + (*q++ - '0'); if (i == 13) g_klb = v; while (*q == ' ' || *q == ',') q++; if (*q == ']' || !*q) break; }
        break;
    }
    void* u = LoadLibraryA("user32.dll"); void* k = LoadLibraryA("kernel32.dll");
    if (!u || !k || g_klb <= 0 || g_klb > 254) { g_klb = 0; return; }
    g_kkey = (GlKey)GetProcAddress(u, "GetAsyncKeyState"); g_kfg = (GlFg)GetProcAddress(u, "GetForegroundWindow"); g_kwpid = (GlWinPid)GetProcAddress(u, "GetWindowThreadProcessId");
    GlPid cp = (GlPid)GetProcAddress(k, "GetCurrentProcessId"); g_kpid = cp ? cp() : 0;
    if (!g_kkey || !g_kfg || !g_kwpid || !g_kpid) g_klb = 0;
}
static uint16_t gl_xpad() {
    if (!g_xtry) { g_xtry = 1; const char* dl[3] = { "xinput1_4.dll", "xinput1_3.dll", "xinput9_1_0.dll" };
        for (int i = 0; i < 3 && !g_xget; i++) { void* h = LoadLibraryA(dl[i]); if (h) g_xget = (GlXGet)GetProcAddress(h, "XInputGetState"); }
        gl_kb_init();
        logs(g_xget ? "steel fists: XInput found - the left bumper is read straight from the pad\r\n" : "steel fists: no XInput\r\n");
        if (g_klb) { logs("left bumper: also key "); logn((uint32_t)g_klb); logs(" (settings.toml, White / LB)\r\n"); } else logs("left bumper: no keyboard key for it in settings.toml\r\n");
        flush_log(); }
    uint16_t all = 0;
    if (g_xget) for (uint32_t i = 0; i < 4; i++) { GlXPad pd; if (g_xget(i, &pd) == 0) all |= pd.buttons; }
    if (g_klb && (g_kkey(g_klb) & 0x8000)) { uint32_t pid = 0; void* w = g_kfg(); if (w) g_kwpid(w, &pid); if (pid == g_kpid) all |= 0x0100u; }
    return all;
}
// ---- v112 STEEL FISTS (Hulk: Ultimate Destruction's car gloves; Alex 2026-11-19: "Can we just have it turn into the boxing glove
// models from Ultimate Destruction, and can we use that animation?" ... "No, do it all now") ----
// A BRUTE (actor+0x210 == 2) carrying an object presses the pad's LEFT BUMPER (read from XInput, v104):
//  1. The carry ends the game's own way (handles +0xF8 / +0xFC / +0x100 cleared, the hold layer off, state 2) but the car stays a
//     keyframed body on the held layer (as it was while carried) and is posed by us every frame between the brute's hands.
//  2. The brute plays UD's car-rip (hlk_weap_obj_manip_rip, retargeted onto the brute skeleton: mods\turlin_steelrip.nad, an Xbox
//     animation record). It is loaded once into guest memory (pointers fixed as the game's loader does: tracks +0x30, each track's
//     keys +12, events +0x40, extras +0x48) and played through the brute's own CarryTossSmash motion: that motion-set entry's clip
//     (set = actor+0x1D0: groups +0x24 / +0x28, 0x2C each; entries +0x24 / +0x28, 0x18 each: state +0, clip +4) is swapped for the
//     rip, the motion played (sub_0009F910 via call_play), and the entry put back 4.5 s later. Motion ids: the game's state-name
//     table at 0x4F3508 + 4 x id (filled at start: Walk 1, Run 2, Stand 4, Attack1 0x27, CatchObject 224, action1 334 = the gun's
//     shot); CarryTossSmash = 231, in every brute's motion set (Brute.nms).
//  3. At the slam (2.1 s: the hands meet in the clip) the car goes 300 m down (keyframed) and the GLOVES come on: two stage objects
//     (turglove_l<n> / turglove_r<n>, sf/sfstages.py: found by model name in the stage-object hook) whose meshes are the UD gloves
//     in the brute's BIND space. Each frame each glove's matrix = its hand bone's SKIN matrix ([model+0x64] + 64 x bone; hand bones
//     43 L / 27 R), so it follows the hand exactly as the hand's skin does (row or column layout found once by checking the skin
//     against the bone's world position [model+0xB0] + 16 x bone). Keyframed, held layer: they push nothing and nothing hits them.
//  4. While worn: damage x2 (the 5 damage tuning slots point at our own floats, as Z's stats do) and every hit counted (an opponent
//     within 4.5 m loses health while the brute plays an attack). After 8 hits (or 2 minutes, or the left bumper again) the gloves
//     CRUMBLE: they are parked again and the car comes back between the fists, is dropped the game's way and breaks (v109/v111).
// v113 (Alex on v112: "he does the animation, but the car just kind of stays still. Can we have it rip in half as he pulls it apart.
// Also the gloves should be bigger"): the car TEARS IN TWO at the left bumper: each car model a car stage can lift has a front and a
// back half (stage objects turhalf_<car><f|b>, sf/sfhalves.py: the car's own mesh cut across the middle, baked round the right / left
// hand in bind space) posed by the hands' skin matrices like the gloves; the car itself goes 300 m down at once. v112's car never
// moved: the carry leaves bit 31 of obj+60 set (the game's drop clears it) - cleared now. Hits: v112 counted none (its 8-slot health
// list was churned by every other actor) - now 32 slots, fighters only (max health > 1). Gloves 0.60 (was 0.42) of UD's size.
// v114 (Alex on v113: "They do not crumble after 8 hits. They just stay on. Let's have them start on fire. And include an explosion
// effect on punch. This should last for 4 strikes, then the gloves should fall off after 8"): v113's hits came 4.5-7.5 m from the
// brute (the victim is knocked back before the game takes its health), so a strike = a melee attack motion (ids 39-64 attacks,
// 92-93 dodge-exit attacks; not throws or ranged) within 9 m, one per 0.4 s. The gloves come on BURNING (controller sfGloveFire on
// the brute: flames, smoke, a light at both hand markers, markertype 21 index 1 R / 2 L); each of the first 4 strikes EXPLODES at
// the hand nearer the victim (sfPunchExpR / L: a fireball, sparks, the car-explosion sound 254); after the 4th the fire goes out
// (effect find sub_00213360 + stop [vt+0xD8]). After 8 strikes (or the time limit, or the left bumper) the gloves FALL OFF: off the
// held layer, dynamic, woken - they drop from the hands - and are parked again 6 s later. The car stays gone.
// Numbers: mods\turlin_steelfists.txt ("key value" lines: damage, hits, on_ms, life_s, car_fwd, car_down), read at start.
X86_EXTERN_FUNC(sub_0020A7D0);
static uint32_t call_play(X86Context& ctx, uint8_t* base, uint32_t actor, uint32_t motion);
static int is_attack(uint32_t m);
static uint32_t anim_of(uint8_t* base, uint32_t actor);
struct SfCfg { float dmg; uint32_t hits, on_ms, life_ms; float car_fwd, car_down; uint32_t fire; };
static SfCfg g_sfc = { 2.0f, 8u, 2100u, 120000u, 2.0f, 0.7f, 4u };
static int g_sfc_read = 0;
static uint32_t g_gob[4];                   // glove objects: 0 = L1, 1 = R1, 2 = L2, 3 = R2
static const char* SF_CAR[7][2] = { { "taxi_nolights", "tn" }, { "taxi", "tx" }, { "futurecar", "fc" }, { "deliverytruck", "dt" }, { "policecar", "pc" }, { "ralleycar", "rc" }, { "minivan", "mv" } };
static uint32_t g_half[7][2];               // torn halves by car: [car][0 front (right hand), 1 back (left hand)]
static uint32_t g_gmem = 0;                 // guest scratch (matrices, the hand query)
static uint32_t g_rip = 0, g_ripTried = 0;  // the rip clip in guest memory
static const float SF_BIND[2][3] = { { -0.9818f, -0.0158f, 1.7603f }, { 0.9818f, -0.0158f, 1.7603f } };   // L / R hand at rest
static const uint32_t SF_BONE[2] = { 43u, 27u };
static const float SF_GC[2][3] = { { -1.0718f, 0.0139f, 1.7342f }, { 1.0718f, 0.0139f, 1.7342f } };   // each glove's centre (bind space)
struct Fist { uint32_t half[2], fire, tfall, atkm, atkdone; uint32_t actor, car, t0, phase, hits, lasthit, entry, oldclip, played, conv, logged, at[5], was[5]; float boost[5]; };
static Fist g_fist[2];
static uint32_t g_sfhp_a[32]; static float g_sfhp[32]; static uint32_t g_sfhp_n = 0, g_sfmiss = 0;
static void sf_cfg() {
    if (g_sfc_read) return; g_sfc_read = 1;
    char p[700]; path(p, "mods\\turlin_steelfists.txt");
    static uint8_t b[2048]; uint32_t n = read_file(p, b, sizeof(b) - 1); if (n == ~0u) return; b[n] = 0;
    const char* keys[7] = { "damage", "hits", "on_ms", "life_s", "car_fwd", "car_down", "fire_hits" };
    for (uint32_t i = 0; i < n; ) {
        uint32_t e = i; while (e < n && b[e] != '\n') e++;
        for (int k = 0; k < 7; k++) {
            uint32_t j = 0; while (keys[k][j] && i + j < e && b[i + j] == (uint8_t)keys[k][j]) j++;
            if (keys[k][j]) continue;
            uint32_t q = i + j; while (q < e && (b[q] == ' ' || b[q] == '\t' || b[q] == '=')) q++;
            float v = 0.f, d = 0.f; int neg = 0, any = 0; if (q < e && b[q] == '-') { neg = 1; q++; }
            for (; q < e; q++) { if (b[q] >= '0' && b[q] <= '9') { any = 1; if (d > 0.f) { v += (float)(b[q] - '0') * d; d *= 0.1f; } else v = v * 10.f + (float)(b[q] - '0'); } else if (b[q] == '.' && d == 0.f) d = 0.1f; else break; }
            if (!any) continue; if (neg) v = -v;
            if (k == 0) g_sfc.dmg = v; else if (k == 1) g_sfc.hits = (uint32_t)v; else if (k == 2) g_sfc.on_ms = (uint32_t)v; else if (k == 3) g_sfc.life_ms = (uint32_t)(v * 1000.f); else if (k == 4) g_sfc.car_fwd = v; else if (k == 5) g_sfc.car_down = v; else g_sfc.fire = (uint32_t)v;
        }
        i = e + 1;
    }
    logs("steel fists: mods\\turlin_steelfists.txt read\r\n");
}
// the stage-object hook: "turglove_<l|r><1|2>"
static char sf_lc(char c) { return (c >= 'A' && c <= 'Z') ? (char)(c + 32) : c; }
static int sf_lcat(const char* nm, uint32_t i, const char* w) { uint32_t j = 0; while (w[j] && nm[i + j] && sf_lc(nm[i + j]) == w[j]) j++; return !w[j]; }
static int sf_carcode(const char* nm) {   // which car a model name is (longest name first), -1 = none
    for (int c = 0; c < 7; c++) for (uint32_t i = 0; nm[i]; i++) if (sf_lcat(nm, i, SF_CAR[c][0])) return c;
    return -1;
}
static void sf_register(uint8_t* base, uint32_t obj, const char* nm) {
    for (uint32_t i = 0; nm[i]; i++) if (sf_lcat(nm, i, "turhalf_")) {
        const char* c = nm + i + 8;
        for (int k = 0; k < 7; k++) if (c[0] == SF_CAR[k][1][0] && c[1] == SF_CAR[k][1][1] && (c[2] == 'f' || c[2] == 'b')) {
            g_half[k][c[2] == 'f' ? 0 : 1] = obj; logs("steel fists: torn half "); logs(nm); logs(" = "); logx(obj); logs("\r\n"); flush_log(); return; }
        return;
    }
    for (uint32_t i = 0; nm[i]; i++) {
        const char* w = "turglove_"; uint32_t j = 0; while (w[j] && nm[i + j] == w[j]) j++;
        if (w[j]) continue;
        char s = nm[i + j], c = nm[i + j + 1]; if ((s != 'l' && s != 'r') || (c != '1' && c != '2')) return;
        uint32_t k = (uint32_t)(c - '1') * 2u + (s == 'r' ? 1u : 0u); g_gob[k] = obj;
        logs("steel fists: glove object "); logs(nm); logs(" = "); logx(obj); logs("\r\n"); flush_log(); return;
    }
}
static uint32_t sf_glove(uint8_t* base, uint32_t k) {   // still ours (the same stage)?
    uint32_t o = g_gob[k]; if (!gptr(o) || !gptr(X86_MEM32(o + 408u))) return 0;
    char nm[48]; sh_name(base, sh_model(base, o), nm); if (!sh_has(nm, "turglove_")) { g_gob[k] = 0; return 0; }
    return o;
}
static uint32_t sf_halfobj(uint8_t* base, uint32_t o) {
    if (!gptr(o) || !gptr(X86_MEM32(o + 408u))) return 0;
    char nm[48]; sh_name(base, sh_model(base, o), nm); return sh_has(nm, "turhalf_") ? o : 0;
}
static void sf_place(X86Context& ctx, uint8_t* base, uint32_t obj, uint32_t M) {   // keyframed body + drawn matrix to M (16 floats)
    uint32_t a1[1] = { M }; gcall(ctx, base, 0, 0x000563F0u, obj, a1, 1);
    for (uint32_t k = 0; k < 64u; k += 4) X86_MEM32(obj + 144u + k) = X86_MEM32(M + k);
}
static void sf_hold(X86Context& ctx, uint8_t* base, uint32_t obj) {   // keyframed, on the held layer
    uint32_t one[1] = { 1 }; gcall(ctx, base, 0, 0x00056810u, obj, one, 1);
    uint32_t one2[1] = { 1 }; gcall(ctx, base, 0, 0x000AC1C0u, obj, one2, 1);
}
static void sf_park(X86Context& ctx, uint8_t* base, uint32_t obj, const float* at) {
    uint32_t M = g_gmem + 0xC0u;
    for (uint32_t k = 0; k < 16u; k++) X86_MEMF32(M + 4u * k) = (k % 5u == 0u) ? 1.f : 0.f;
    X86_MEMF32(M + 0x30u) = at[0]; X86_MEMF32(M + 0x34u) = at[1]; X86_MEMF32(M + 0x38u) = at[2];
    sf_place(ctx, base, obj, M);
}
// the rip clip into guest memory, pointers fixed
static void sf_load_rip(X86Context& ctx, uint8_t* base) {
    if (g_ripTried) return; g_ripTried = 1;
    char p[700]; path(p, "mods\\turlin_steelrip.nad");
    static uint8_t b[262144]; uint32_t n = read_file(p, b, sizeof(b)); if (n == ~0u || n < 0x50u) { logs("steel fists: no mods\\turlin_steelrip.nad - gloves without the rip animation\r\n"); return; }
    uint32_t g = guest_malloc(ctx, base, n + 32u); if (!g) return; g = (g + 15u) & ~15u;
    for (uint32_t i = 0; i < n; i++) X86_MEM8(g + i) = b[i];
    uint32_t ntr = X86_MEM32(g + 0x2Cu), nev = X86_MEM32(g + 0x3Cu), nex = X86_MEM32(g + 0x44u), o = 0x50u + 16u * ntr;
    X86_MEM32(g + 0x30u) = g + 0x50u;
    for (uint32_t t = 0; t < ntr; t++) { uint32_t tr = g + 0x50u + 16u * t; X86_MEM32(tr + 12u) = g + o; o += 12u * X86_MEM32(tr + 8u); }
    X86_MEM32(g + 0x40u) = nev ? g + o : 0; o += 12u * nev;
    X86_MEM32(g + 0x48u) = nex ? g + o : 0; o += 0x50u * nex;
    if (o > n) { logs("steel fists: turlin_steelrip.nad is cut short - not used\r\n"); return; }
    g_rip = g; logs("steel fists: rip animation loaded ("); logn(ntr); logs(" tracks, "); gl_logf(X86_MEMF32(g + 0x28u)); logs(" frames)\r\n"); flush_log();
}
// the actor's motion-set entry for state st (0 = none)
static uint32_t sf_entry(uint8_t* base, uint32_t actor, uint32_t st) {
    uint32_t set = X86_MEM32(actor + 0x1D0u); if (!gptr(set)) return 0;
    uint32_t ng = X86_MEM32(set + 0x24u);
    for (uint32_t g = 0; g < ng && g < 64u; g++) {
        uint32_t grp = set + 0x28u + g * 0x2Cu, ne = X86_MEM32(grp + 0x24u), ents = X86_MEM32(grp + 0x28u);
        if (!gptr(ents)) continue;
        for (uint32_t e = 0; e < ne && e < 4096u; e++) if (X86_MEM32(ents + e * 0x18u) == st && gptr(X86_MEM32(ents + e * 0x18u + 4u))) return ents + e * 0x18u;
    }
    return 0;
}
static void sf_unswap(uint8_t* base, Fist& F) { if (F.entry && F.oldclip && X86_MEM32(F.entry + 4u) == g_rip) X86_MEM32(F.entry + 4u) = F.oldclip; F.entry = 0; F.oldclip = 0; }
// damage: the 5 damage tuning slots point at the fist's own floats (x damage) while worn
static void sf_boost(X86Context& ctx, uint8_t* base, Fist& F, int on) {
    static uint32_t mem = 0; if (!mem) mem = guest_malloc(ctx, base, 64u); if (!mem) return;
    uint32_t mine = mem + (uint32_t)(&F - g_fist) * 20u;
    if (on) {
        if (g_zn && z_live(ctx, base, F.actor, 0xFFFFFFFFu)) return;      // a Z character's stats are Z's
        uint32_t t = X86_MEM32(F.actor + 0x184u); if (!gptr(t)) return;
        uint32_t arr = X86_MEM32(t + 0x24u), var = X86_MEM32(F.actor + 0x188u);
        for (int i = 0; i < 5; i++) {
            uint32_t at = arr + (STAT_FIELDS[i] * 9u + var) * 4u + 8u, was = X86_MEM32(at); if (!gptr(was)) continue;
            X86_MEMF32(mine + 4u * i) = X86_MEMF32(was) * g_sfc.dmg; F.at[i] = at; F.was[i] = was; X86_MEM32(at) = mine + 4u * i;
        }
    } else for (int i = 0; i < 5; i++) { if (F.at[i] && X86_MEM32(F.at[i]) == mine + 4u * (uint32_t)i) X86_MEM32(F.at[i]) = F.was[i]; F.at[i] = 0; }
}
// the hands: world position of bone b
static void sf_bonepos(uint8_t* base, uint32_t model, uint32_t b, float* v) { uint32_t q = X86_MEM32(model + 0xB0u) + 16u * b; v[0] = X86_MEMF32(q); v[1] = X86_MEMF32(q + 4u); v[2] = X86_MEMF32(q + 8u); }
static uint32_t sf_pose_update(X86Context& ctx, uint8_t* base, uint32_t actor) {   // the model's pose this frame (sub_0020A210 via the attachment query)
    uint32_t model = X86_MEM32(actor + 0x1CCu); if (!gptr(model)) return 0;
    uint32_t a[4] = { 23u, 1u, g_gmem, actor + 0x90u }; gcall(ctx, base, sub_0020A7D0, 0, model, a, 4);
    return gptr(X86_MEM32(model + 0x64u)) && gptr(X86_MEM32(model + 0xB0u)) ? model : 0;
}
// skin matrix of bone b as an object matrix at M (rows: x, y, z axes, translation), in the layout F.conv found (1 rows, 2 columns)
static int sf_skin(uint8_t* base, Fist& F, uint32_t model, int h, uint32_t M) {
    uint32_t S = X86_MEM32(model + 0x64u) + 64u * SF_BONE[h];
    float m[16]; for (int k = 0; k < 16; k++) m[k] = X86_MEMF32(S + 4u * (uint32_t)k);
    float bp[3]; sf_bonepos(base, model, SF_BONE[h], bp); const float* x = SF_BIND[h];
    if (!F.conv) {
        float r[3], c[3], er = 0.f, ec = 0.f;
        for (int i = 0; i < 3; i++) { r[i] = x[0] * m[i] + x[1] * m[4 + i] + x[2] * m[8 + i] + m[12 + i]; c[i] = x[0] * m[4 * i] + x[1] * m[4 * i + 1] + x[2] * m[4 * i + 2] + m[4 * i + 3]; er += (r[i] - bp[i]) * (r[i] - bp[i]); ec += (c[i] - bp[i]) * (c[i] - bp[i]); }
        er = __builtin_sqrtf(er); ec = __builtin_sqrtf(ec);
        F.conv = er <= ec ? (er < 0.3f ? 1u : 3u) : (ec < 0.3f ? 2u : 3u);
        logs("steel fists: hand skin check - rows off by "); gl_logf(er); logs(" m, columns off by "); gl_logf(ec); logs(" m -> ");
        logs(F.conv == 1 ? "rows\r\n" : F.conv == 2 ? "columns\r\n" : "neither: gloves follow the hand bone with the fighter's turn\r\n");
        logs("steel fists: hand bone at "); gl_logf(bp[0]); logs(","); gl_logf(bp[1]); logs(","); gl_logf(bp[2]); logs(", axis lengths "); gl_logf(__builtin_sqrtf(m[0] * m[0] + m[1] * m[1] + m[2] * m[2])); logs(" "); gl_logf(__builtin_sqrtf(m[0] * m[0] + m[4] * m[4] + m[8] * m[8])); logs("\r\n"); flush_log();
    }
    float o[16];
    if (F.conv == 1) for (int k = 0; k < 16; k++) o[k] = m[k];
    else if (F.conv == 2) { for (int r = 0; r < 3; r++) for (int c = 0; c < 3; c++) o[4 * r + c] = m[4 * c + r]; for (int c = 0; c < 3; c++) o[12 + c] = m[4 * c + 3]; o[3] = o[7] = o[11] = 0.f; o[15] = 1.f; }
    else {      // fall back: the fighter's turn, the glove's bind offset from the hand kept
        uint32_t A = F.actor; for (int r = 0; r < 3; r++) for (int c = 0; c < 3; c++) o[4 * r + c] = X86_MEMF32(A + 0x90u + 16u * (uint32_t)r + 4u * (uint32_t)c);
        for (int c = 0; c < 3; c++) o[12 + c] = bp[c] - (x[0] * o[c] + x[1] * o[4 + c] + x[2] * o[8 + c]);
        o[3] = o[7] = o[11] = 0.f; o[15] = 1.f;
    }
    for (int k = 0; k < 16; k++) X86_MEMF32(M + 4u * (uint32_t)k) = o[k];
    return 1;
}
static void sf_car_pose(X86Context& ctx, uint8_t* base, Fist& F, uint32_t model) {   // the car between the hands, the fighter's turn
    float L[3], R[3]; sf_bonepos(base, model, SF_BONE[0], L); sf_bonepos(base, model, SF_BONE[1], R);
    uint32_t A = F.actor, M = g_gmem + 0x80u;
    for (uint32_t k = 0; k < 12u; k++) X86_MEM32(M + 4u * k) = X86_MEM32(A + 0x90u + 4u * k);
    X86_MEMF32(M + 0x0Cu) = 0.f; X86_MEMF32(M + 0x1Cu) = 0.f; X86_MEMF32(M + 0x2Cu) = 0.f; X86_MEMF32(M + 0x3Cu) = 1.f;
    for (uint32_t c = 0; c < 3u; c++) X86_MEMF32(M + 0x30u + 4u * c) = 0.5f * (L[c] + R[c]) + g_sfc.car_fwd * X86_MEMF32(A + 0xA0u + 4u * c) - g_sfc.car_down * X86_MEMF32(A + 0xB0u + 4u * c);
    sf_place(ctx, base, F.car, M);
}
static void sf_gloves_park(X86Context& ctx, uint8_t* base, Fist& F) {
    int q = (int)(&F - g_fist);
    for (int h = 0; h < 2; h++) { uint32_t o = sf_glove(base, (uint32_t)(2 * q + h)); if (!o) continue; float at[3] = { X86_MEMF32(F.actor + 0xC0u) + 2.f * (float)h, X86_MEMF32(F.actor + 0xC4u), X86_MEMF32(F.actor + 0xC8u) - 300.f }; sf_park(ctx, base, o, at); }
}
static void sf_halves_park(X86Context& ctx, uint8_t* base, Fist& F) {
    for (int h = 0; h < 2; h++) { uint32_t o = sf_halfobj(base, F.half[h]); if (o) { float at[3] = { X86_MEMF32(F.actor + 0xC0u) - 2.f - 2.f * (float)h, X86_MEMF32(F.actor + 0xC4u), X86_MEMF32(F.actor + 0xC8u) - 300.f }; sf_park(ctx, base, o, at); } F.half[h] = 0; }
}
// the car back between the fists, dropped the game's way (v109) and broken (v111): the crumble
static void sf_burst(X86Context& ctx, uint8_t* base, Fist& F, uint32_t model) {
    uint32_t lo = F.car; if (!gptr(lo) || !gptr(X86_MEM32(lo + 408u))) return;
    if (model) sf_car_pose(ctx, base, F, model);
    uint32_t m1[1] = { lo + 144u }; gcall(ctx, base, 0, 0x000563F0u, lo, m1, 1);
    uint32_t m2[1] = { lo }; gcall(ctx, base, 0, 0x00056980u, F.actor, m2, 1);
    gcall(ctx, base, 0, 0x000AC170u, lo, 0, 0);
    uint32_t ovt = X86_MEM32(lo), f112 = gptr(ovt) ? X86_MEM32(ovt + 112u) : 0;
    if (f112) { uint32_t z1[1] = { 0 }; gcall(ctx, base, 0, f112, lo, z1, 1); }
    uint32_t z2[1] = { 0 }; gcall(ctx, base, 0, 0x00056810u, lo, z2, 1);
    gcall(ctx, base, 0, 0x00052EB0u, lo, 0, 0);
    X86_MEM32(lo + 60u) &= 0x7FFFFFFFu;
    if (X86_MEM32(lo + 672u) & 64u) { g_shOn = 1; g_shN = 0; for (int q = 0; q < 2 && g_shN == 0; q++) { uint32_t b5[5] = { 12u, 0, 0, 0, 0 }; gcall(ctx, base, sub_000A65E0, 0, lo, b5, 5); } g_shOn = 0; logs("steel fists: the car bursts into "); logn(g_shN); logs(" pieces\r\n"); }
}
X86_EXTERN_FUNC(sub_00213360);
X86_EXTERN_FUNC(sub_00214300);
static uint32_t g_sfx = 0;
static void sf_fx_name(X86Context& ctx, uint8_t* base, const char* n) { if (!g_sfx) g_sfx = guest_malloc(ctx, base, 64u); if (!g_sfx) return; uint32_t k = 0; for (; n[k] && k < 60u; k++) X86_MEM8(g_sfx + k) = (uint8_t)n[k]; X86_MEM8(g_sfx + k) = 0; }
static void sf_fx_start(X86Context& ctx, uint8_t* base, uint32_t actor, const char* n) {
    sf_fx_name(ctx, base, n); if (!g_sfx) return;
    uint32_t fa[3] = { g_sfx, 0xFFu, 0xFFu }; uint32_t fx = gcall(ctx, base, sub_00214300, 0, actor, fa, 3);
    if (gptr(fx)) gcall(ctx, base, 0, X86_MEM32(X86_MEM32(fx) + 0xE0u), fx, 0, 0);
    else { static int miss = 0; if (miss++ < 6) { logs("steel fists: effect "); logs(n); logs(" did not start\r\n"); flush_log(); } }
}
static void sf_fx_stop(X86Context& ctx, uint8_t* base, uint32_t actor, const char* n) {
    sf_fx_name(ctx, base, n); if (!g_sfx) return;
    for (int t = 0; t < 4; t++) { uint32_t a[2] = { g_sfx, 0u }; uint32_t fx = gcall(ctx, base, sub_00213360, 0, actor, a, 2); if (!gptr(fx)) break; gcall(ctx, base, 0, X86_MEM32(X86_MEM32(fx) + 0xD8u), fx, 0, 0); }
}
static void sf_fire_out(X86Context& ctx, uint8_t* base, Fist& F) { if (F.fire && gptr(F.actor)) sf_fx_stop(ctx, base, F.actor, "sfGloveFire"); F.fire = 0; }
static void sf_off(X86Context& ctx, uint8_t* base, Fist& F, const char* why);
// v114: the gloves drop from the hands (dynamic, off the held layer, woken); parked again 6 s later
static void sf_fall(X86Context& ctx, uint8_t* base, Fist& F, const char* why) {
    if (F.phase != 2) { sf_off(ctx, base, F, why); return; }
    int q = (int)(&F - g_fist);
    sf_unswap(base, F); sf_boost(ctx, base, F, 0); sf_fire_out(ctx, base, F);
    for (int h = 0; h < 2; h++) { uint32_t o = sf_glove(base, (uint32_t)(2 * q + h)); if (!o) continue;
        uint32_t m1[1] = { o + 144u }; gcall(ctx, base, 0, 0x000563F0u, o, m1, 1);
        gcall(ctx, base, 0, 0x000AC170u, o, 0, 0);
        uint32_t z2[1] = { 0 }; gcall(ctx, base, 0, 0x00056810u, o, z2, 1);
        gcall(ctx, base, 0, 0x00052EB0u, o, 0, 0); }
    F.phase = 3; F.tfall = X86_MEM32(CLOCK);
    logs("steel fists: the gloves FALL OFF ("); logs(why); logs(", "); logn(F.hits); logs(" strikes)\r\n"); flush_log();
}
static void sf_off(X86Context& ctx, uint8_t* base, Fist& F, const char* why) {
    if (!F.phase) return;
    uint32_t model = gptr(F.actor) ? X86_MEM32(F.actor + 0x1CCu) : 0;
    sf_unswap(base, F); sf_boost(ctx, base, F, 0); sf_fire_out(ctx, base, F); sf_gloves_park(ctx, base, F); sf_halves_park(ctx, base, F);
    if (F.phase == 1) { if (gptr(model) && gptr(X86_MEM32(model + 0xB0u))) sf_burst(ctx, base, F, model); else sf_burst(ctx, base, F, 0); }      // stopped mid-rip: the car comes back and bursts
    logs("steel fists: gloves off ("); logs(why); logs(", "); logn(F.hits); logs(" hits)\r\n"); flush_log();
    F.phase = 0; F.car = 0;
}
// LEFT BUMPER while a brute carries object lo
static void sf_start(X86Context& ctx, uint8_t* base, uint32_t owner, uint32_t actor, uint32_t lo) {
    sf_cfg(); if (!g_gmem) g_gmem = guest_malloc(ctx, base, 0x100u); if (!g_gmem) return;
    int q = -1; for (int i = 0; i < 2; i++) if (g_fist[i].actor == actor) q = i;
    if (q < 0) for (int i = 0; i < 2; i++) if (!g_fist[i].phase && q < 0) q = i;
    if (q < 0) q = 0;
    Fist& F = g_fist[q]; if (F.phase) sf_off(ctx, base, F, "a new car");
    // the carry ends (v107/v109) but the car stays keyframed on the held layer: we pose it
    uint32_t ovt = X86_MEM32(lo), f112 = gptr(ovt) ? X86_MEM32(ovt + 112u) : 0;
    if (f112) { uint32_t z1[1] = { 0 }; gcall(ctx, base, 0, f112, lo, z1, 1); }
    sf_hold(ctx, base, lo);
    X86_MEM32(lo + 60u) &= 0x7FFFFFFFu;      // v113: the carried bit (the game's drop clears it): with it set our pose never held
    X86_MEM32(owner + 0xF8u) = 0; X86_MEM32(owner + 0xFCu) = 0;
    uint32_t mdl = X86_MEM32(actor + 460u), lay = gptr(mdl) ? X86_MEM32(mdl + 184u) : 0;
    if (gptr(lay)) { uint32_t z0[1] = { 0 }; gcall(ctx, base, 0, 0x0020D110u, lay, z0, 1); }
    uint32_t vt = X86_MEM32(owner), setst = gptr(vt) ? X86_MEM32(vt + 20u) : 0;
    if (setst) { uint32_t s2[1] = { 2 }; gcall(ctx, base, 0, setst, owner, s2, 1); }
    X86_MEM32(owner + 0x100u) = 0;
    F.fire = 0; F.tfall = 0; F.actor = actor; F.car = lo; F.t0 = X86_MEM32(CLOCK); F.phase = 1; F.hits = 0; F.lasthit = 0; F.conv = 0; F.logged = 0; F.played = 0;
    // v113: the car tears in two - its halves in the hands, the car itself away
    { char cn[48]; sh_name(base, sh_model(base, lo), cn); int c = sf_carcode(cn); F.half[0] = F.half[1] = 0;
      if (c >= 0) { F.half[0] = sf_halfobj(base, g_half[c][0]); F.half[1] = sf_halfobj(base, g_half[c][1]); }
      for (int q2 = 0; q2 < 2; q2++) if (&g_fist[q2] != &F && g_fist[q2].phase) for (int h = 0; h < 2; h++) for (int h2 = 0; h2 < 2; h2++) if (g_fist[q2].half[h2] == F.half[h]) F.half[h] = 0;   // in the other brute's hands
      logs("steel fists: the car is "); logs(cn); logs(c >= 0 ? (F.half[0] && F.half[1] ? " - torn in two\r\n" : " - its halves are not on this stage (or in use): it stays whole\r\n") : " - no halves made for it: it stays whole\r\n");
      if (F.half[0] && F.half[1]) { for (int h = 0; h < 2; h++) sf_hold(ctx, base, F.half[h]);
          float at[3] = { X86_MEMF32(actor + 0xC0u), X86_MEMF32(actor + 0xC4u), X86_MEMF32(actor + 0xC8u) - 300.f }; sf_park(ctx, base, lo, at);
          logs("steel fists: the car went to"); gl_where(base, lo); logs("\r\n"); }
      else F.half[0] = F.half[1] = 0; }
    // the rip
    sf_load_rip(ctx, base);
    uint32_t st = 231u, e = g_rip ? sf_entry(base, actor, st) : 0;      // 231 = CarryTossSmash (motion ids = the name table 0x4F3508 + 4 x id)
    if (e) {
        F.entry = e; F.oldclip = X86_MEM32(e + 4u);
        logs("steel fists: CarryTossSmash (state "); logn(st); logs(") clip "); logx(F.oldclip); logs(" header");
        for (uint32_t k = 0x20u; k < 0x50u; k += 4u) { logs(" "); logx(X86_MEM32(F.oldclip + k)); } logs("\r\n            rip header");
        for (uint32_t k = 0x20u; k < 0x50u; k += 4u) { logs(" "); logx(X86_MEM32(g_rip + k)); } logs("\r\n");
        X86_MEM32(e + 4u) = g_rip;
        F.played = call_play(ctx, base, actor, st);
        logs(F.played != 0xFFFFFFFFu ? "steel fists: the rip plays\r\n" : "steel fists: the rip did not play\r\n");
        if (F.played == 0xFFFFFFFFu) sf_unswap(base, F);
    } else { logs("steel fists: no rip ("); logs(g_rip ? "no CarryTossSmash in the motion set" : "no clip"); logs(")\r\n"); }
    int have = (sf_glove(base, (uint32_t)(2 * q)) ? 1 : 0) + (sf_glove(base, (uint32_t)(2 * q + 1)) ? 1 : 0);
    logs("steel fists: LEFT BUMPER - "); logstr(base, actor + 212u); logs(" rips the car "); logx(lo); logs(", glove pair "); logn((uint32_t)q + 1u); logs(": "); logn((uint32_t)have); logs(" of 2 glove objects on this stage\r\n"); flush_log();
}
static void sf_tick(X86Context& ctx, uint8_t* base, uint32_t actor) {
    for (int q = 0; q < 2; q++) {
        Fist& F = g_fist[q]; if (!F.phase || F.actor != actor) continue;
        uint32_t now = X86_MEM32(CLOCK), dt = now - F.t0;
        if (now < F.t0 || dt > 600000u) { F.phase = 0; continue; }      // a new match: the clock started again
        if (F.phase == 3) { if (now - F.tfall > 6000u) { sf_gloves_park(ctx, base, F); F.phase = 0; F.car = 0; logs("steel fists: fallen gloves put away\r\n"); flush_log(); } continue; }
        uint32_t model = sf_pose_update(ctx, base, actor);
        if (!model) { sf_off(ctx, base, F, "no model"); continue; }
        if (F.entry && dt > 4500u) sf_unswap(base, F);
        if (F.phase == 1) {
            if (F.half[0] && F.half[1]) {      // v113: front half on the right hand, back half on the left
                for (int h = 0; h < 2; h++) { uint32_t o = sf_halfobj(base, F.half[h]); if (!o) continue; uint32_t M = g_gmem + 0x40u; sf_skin(base, F, model, h == 0 ? 1 : 0, M); sf_place(ctx, base, o, M); }
            } else if (gptr(F.car) && gptr(X86_MEM32(F.car + 408u))) sf_car_pose(ctx, base, F, model);
            if (dt < g_sfc.on_ms) continue;
            // the slam: the halves (or the car) away, the gloves on
            sf_halves_park(ctx, base, F);
            if (gptr(F.car) && gptr(X86_MEM32(F.car + 408u))) { float at[3] = { X86_MEMF32(actor + 0xC0u), X86_MEMF32(actor + 0xC4u), X86_MEMF32(actor + 0xC8u) - 300.f }; sf_park(ctx, base, F.car, at); }
            for (int h = 0; h < 2; h++) { uint32_t o = sf_glove(base, (uint32_t)(2 * q + h)); if (o) sf_hold(ctx, base, o); }
            sf_boost(ctx, base, F, 1); F.phase = 2;
            sf_fx_start(ctx, base, actor, "sfGloveFire"); F.fire = 1;      // v114: they come on burning
            logs("steel fists: gloves ON and BURNING (damage x"); gl_logf(g_sfc.dmg); logs(", fire + explosions for "); logn(g_sfc.fire); logs(" strikes, fall off after "); logn(g_sfc.hits); logs(")\r\n"); flush_log();
        }
        for (int h = 0; h < 2; h++) {
            uint32_t o = sf_glove(base, (uint32_t)(2 * q + h)); if (!o) continue;
            uint32_t M = g_gmem + 0x40u; sf_skin(base, F, model, h, M); sf_place(ctx, base, o, M);
        }
        if (F.logged < 6 && dt > 2600u + 2000u * F.logged) {
            F.logged++; float hp[3], gp[3]; sf_bonepos(base, model, SF_BONE[0], hp); uint32_t o = sf_glove(base, (uint32_t)(2 * q));
            logs("steel fists: left hand "); gl_logf(hp[0]); logs(","); gl_logf(hp[1]); logs(","); gl_logf(hp[2]);
            if (o) { uint32_t M = o + 144u; for (int c = 0; c < 3; c++) gp[c] = SF_GC[0][0] * X86_MEMF32(M + 4u * (uint32_t)c) + SF_GC[0][1] * X86_MEMF32(M + 16u + 4u * (uint32_t)c) + SF_GC[0][2] * X86_MEMF32(M + 32u + 4u * (uint32_t)c) + X86_MEMF32(M + 48u + 4u * (uint32_t)c);
                logs(", left glove centre "); gl_logf(gp[0]); logs(","); gl_logf(gp[1]); logs(","); gl_logf(gp[2]); gl_where(base, o); }
            logs(", hits "); logn(F.hits); logs("\r\n"); flush_log();
        }
        if (F.phase == 2 && F.hits >= g_sfc.hits) sf_fall(ctx, base, F, "strikes");
        else if (F.phase == 2 && dt > g_sfc.life_ms) sf_fall(ctx, base, F, "time");
    }
}
// every actor every frame (sub_00063EB0): a fighter near a gloved brute losing health while he attacks = a glove strike.
// v115 (Alex: "Can we count blocked hits towards the count though?"): a BLOCKED one counts too - the fighter starts a block reaction
// (motions 79-84 BlockHardRedirect .. BlockBreakLarge, 119-122 BlockreactZero .. BlockReactLarge) while the brute attacks within
// 9 m; one per brute attack (a new attack = his motion changes) and 0.4 s apart, as hits are.
static uint32_t g_sfmv[32];
static int sf_blockreact(uint32_t m) { return (m >= 79u && m <= 84u) || (m >= 119u && m <= 122u); }
static void sf_strike(X86Context& ctx, uint8_t* base, Fist& F, const float* pe, uint32_t m, float was, float hp, int blocked) {
    F.lasthit = X86_MEM32(CLOCK); F.hits++; F.atkdone = 1;
    logs("steel fists: glove strike "); logn(F.hits); logs(" (motion "); logn(m);
    if (blocked) logs(", BLOCKED"); else { logs(", health "); gl_logf(was); logs(" -> "); gl_logf(hp); } logs(")");
    if (F.fire && F.hits <= g_sfc.fire) {      // v114: the punch explodes at the hand nearer the victim
        uint32_t model = X86_MEM32(F.actor + 0x1CCu); int right = 1;
        if (gptr(model) && gptr(X86_MEM32(model + 0xB0u))) { float L[3], R[3]; sf_bonepos(base, model, SF_BONE[0], L); sf_bonepos(base, model, SF_BONE[1], R);
            float dl = 0.f, dr = 0.f; for (int c = 0; c < 3; c++) { dl += (L[c] - pe[c]) * (L[c] - pe[c]); dr += (R[c] - pe[c]) * (R[c] - pe[c]); } right = dr <= dl; }
        sf_fx_start(ctx, base, F.actor, right ? "sfPunchExpR" : "sfPunchExpL"); logs(right ? " - BOOM (right)" : " - BOOM (left)");
        if (F.hits >= g_sfc.fire) { sf_fire_out(ctx, base, F); logs(" - the fire goes out"); }
    }
    logs("\r\n"); flush_log();
}
static void sf_hits(X86Context& ctx, uint8_t* base, uint32_t e) {
    if (!g_fist[0].phase && !g_fist[1].phase) return;
    if (!(X86_MEMF32(e + 0x330u) > 1.f)) return;      // fighters only (max health)
    uint32_t ae = anim_of(base, e), me = gptr(ae) ? X86_MEM32(ae + 0x44u) : 0;
    for (int q = 0; q < 2; q++) if (g_fist[q].phase == 2 && g_fist[q].actor == e && g_fist[q].atkm != me) { g_fist[q].atkm = me; g_fist[q].atkdone = 0; }   // a new attack
    int k = -1; for (uint32_t i = 0; i < 32u; i++) if (g_sfhp_a[i] == e) k = (int)i;
    float hp = X86_MEMF32(e + 0x32Cu);
    if (k < 0) { k = (int)(g_sfhp_n++ & 31u); g_sfhp_a[k] = e; g_sfhp[k] = hp; g_sfmv[k] = me; return; }
    float was = g_sfhp[k]; g_sfhp[k] = hp;
    uint32_t mprev = g_sfmv[k]; g_sfmv[k] = me;
    int hurt = hp < was - 0.2f, block = sf_blockreact(me); (void)mprev;      // in a block reaction (counted once per brute attack)
    if (!hurt && !block) return;
    for (int q = 0; q < 2; q++) {
        Fist& F = g_fist[q]; if (F.phase != 2 || F.actor == e) continue;
        float pa[3], pe[3]; if (!gl_pos(base, F.actor, pa) || !gl_pos(base, e, pe)) continue;
        float dx = pa[0] - pe[0], dy = pa[1] - pe[1], dz = pa[2] - pe[2];
        uint32_t an = anim_of(base, F.actor), m = gptr(an) ? X86_MEM32(an + 0x44u) : 0;
        int melee = (m >= 39u && m <= 64u) || m == 92u || m == 93u;
        uint32_t now = X86_MEM32(CLOCK);
        if (dx * dx + dy * dy + dz * dz > 9.f * 9.f || !melee) {
            if (hurt && g_sfmiss < 12u) { g_sfmiss++; logs("steel fists: a fighter lost health but it was not a glove hit (distance "); gl_logf(__builtin_sqrtf(dx * dx + dy * dy + dz * dz)); logs(" m, the brute's motion "); logn(m); logs(")\r\n"); flush_log(); }
            continue; }
        if (now - F.lasthit < 400u) continue;
        if (hurt) sf_strike(ctx, base, F, pe, m, was, hp, 0);
        else if (!F.atkdone) sf_strike(ctx, base, F, pe, m, was, hp, 1);      // blocked: once per attack
    }
}
// ---- v130: CHAIR THROW + KICK (WWE 2K17 animation 15054; Alex 2026-11-20: "Is there one where you throw the chair to your opponent,
// then kick them while they hold it?" ... "Yes! Add the chair and put that animation in"; button = left bumper, any character that is
// not a brute) ----
// A male / female fighter carrying the stage object 'turchair' (xarena/sm1chair.py: 2K17's steel chair, a dumpster-recipe throwable)
// presses the LEFT BUMPER with another fighter within CK_REACH:
//  1. the carry ends as the steel fists end it (the chair stays keyframed on the held layer: we pose it);
//  2. the MOVE FRAME is the attacker's spot with +y towards the victim; the attacker is turned to it (sub_0004CFE0), the victim is put
//     on his start spot (the table's offset: 1.35 m in front) and given the SAME facing (his clip is in the attacker's frame: in it
//     he stands turned round, facing the attacker);
//  3. both play their half of the move (mods\turlin_chairkick_<male|female|brute>_<attacker|victim>.nad: 2K17's clips retargeted,
//     124 frames at 30 a second, travel on the root) through a motion-set entry whose clip is swapped for 4.6 s, as the car rip is:
//     attacker = CarryTossSmash / CarryTossLarge / Attack1 (first one his set has), victim = HitReactLarge (else FlailLand);
//  4. the chair follows the 2K17 path, frame by frame, from mods\turlin_chairkick.bin (w2k/chairkit.py: the chair's matrix in the
//     attacker's start frame: in his hand, tossed, held in front of the victim's face, kicked away), then is let go (dynamic again);
//  5. at the kick frame the victim loses CK_DMG of his full health (never below 1).
// v131 (Alex on v130: "the chair does the animation, but neither I or the opponent are locked into it. Instead, we can just keep
// doing whatever and the chair just magically goes through the motions" + "it is picked up overhead. Really it should be held up
// more like a parking meter or pipe"; log: both motions "play", the kick and the path worked - call_play only starts a clip on the
// model, the controllers stay free):
//  * both fighters are put into a REAL hit-reaction state, the way the laser stuns ([controller vt+0x94](motion, point, 1, 1.0, 0,
//    the other's handle, 0, 0)): the victim into HitReactLarge, the attacker into HitReactMedium (else Light), each with its clip
//    swapped for his half of the move - the game itself keeps them in it; and while the move runs neither one's buttons count
//    (sub_000B2F70 answers no for both). Their motion is logged every half second.
//  * the chair as a WEAPON: stage object 'turchairw' (xarena/sm1chair.py v2) = a 1-health breakable whose only piece is the chair on
//    the game's prp_propbust_wield template with grip / tip / base markers - swung and carried in one hand like a pipe. The engine
//    breaks each 'turchairw' 1.5 s into the match, so the chair lies there loose from the start; the pieces are remembered and count
//    as the chair for the left bumper (as does anything whose model name has 'turchair': the overhead test chair 'turchairb').
// Body class: actor+0x210 (2 = brute; 1 taken as female, anything else male - logged, so a wrong guess shows in roster.log).
#define CK_REACH 6.0f
#define CK_DMG 0.18f
#define CK_MAXF 200
X86_EXTERN_FUNC(sub_0004CFE0);
X86_EXTERN_FUNC(sub_0003B510);
X86_EXTERN_FUNC(sub_000A65E0);
static uint32_t pym_shift_actor(uint8_t* base, uint32_t actor, const float* p, const float* d);
static float g_ckT[CK_MAXF][12], g_ckVoff[2]; static uint32_t g_ckN = 0, g_ckKick = 0, g_ckRel = 0, g_ckTried = 0;
static uint32_t g_ckClip[3][2], g_ckF[8], g_ckmem = 0;
struct Ck { uint32_t phase, att, vic, chair, t0, entA, oldA, entV, oldV, clipA, clipV, hit, freed, last, stA, stV, logn; float A[12]; float fy[2]; };
static uint32_t g_ckHold[4], g_ckHoldT[4], g_ckW[8], g_ckWn = 0, g_ckRegClock = 0;
static Ck g_ck;
// v190: chair kit files come only from mods (the Chairs add-on); a missing file leaves chairs where they are
static uint32_t kit_file(const char* rel, uint8_t* buf, uint32_t cap) {      // bytes; ~0 = not there / too big
    char p[700]; path(p, rel); return read_file(p, buf, cap);
}
static uint32_t ck_loadclip(X86Context& ctx, uint8_t* base, const char* rel) {
    static uint8_t b[262144]; uint32_t n = kit_file(rel, b, sizeof(b)); if (n == ~0u || n < 0x50u) { logs("chair kick: no "); logs(rel); logs("\r\n"); return 0; }
    uint32_t g = guest_malloc(ctx, base, n + 32u); if (!g) return 0; g = (g + 15u) & ~15u;
    for (uint32_t i = 0; i < n; i++) X86_MEM8(g + i) = b[i];
    uint32_t ntr = X86_MEM32(g + 0x2Cu), nev = X86_MEM32(g + 0x3Cu), nex = X86_MEM32(g + 0x44u), o = 0x50u + 16u * ntr;
    X86_MEM32(g + 0x30u) = g + 0x50u;
    for (uint32_t t = 0; t < ntr; t++) { uint32_t tr = g + 0x50u + 16u * t; X86_MEM32(tr + 12u) = g + o; o += 12u * X86_MEM32(tr + 8u); }
    X86_MEM32(g + 0x40u) = nev ? g + o : 0; o += 12u * nev;
    X86_MEM32(g + 0x48u) = nex ? g + o : 0; o += 0x50u * nex;
    if (o > n) { logs("chair kick: "); logs(rel); logs(" is cut short - not used\r\n"); return 0; }
    return g;
}
static float g_ckSpeed = 1.7f, g_kpSpeed = 1.5f, g_ckDmgMul = 1.f; static uint32_t g_ckWhy = 0;      // g_ckWhy: why ck_start said no (1 nobody in reach, 2 he blocks)
X86_EXTERN_FUNC(sub_00030510);      // v137: how fast the throw and kick / the pick-up play (x 2K17's own speed)
static void ck_speeds() {
    char p[700]; path(p, "mods\\turlin_chairkit.txt");
    static uint8_t b[2048]; uint32_t n = read_file(p, b, sizeof(b) - 1);
    if (n == ~0u) {      // v139: no dial file yet - write the one with the defaults, so the dials can be found
        static const char D[] = "# Chair kit dials (Turlin Engine). Read when the game starts. Delete this file to get the defaults back.\r\n# kick_speed / pick_speed: 1 = the speed WWE 2K17 plays the throw and kick / the pick-up at.\r\n# kick_damage: 1 = the kick hits as hard as one powered strike of whoever holds the chair (2 = twice that, 0.5 = half).\r\n# Each number can be 0.25 to 4.\r\nkick_speed 1.7\r\npick_speed 1.5\r\nkick_damage 1.0\r\n";
        if (GetFileAttributesA(p) == 0xFFFFFFFFu) write_if_changed(p, (const uint8_t*)D, sizeof(D) - 1u);
        return; }
    b[n] = 0;
    const char* keys[3] = { "kick_speed", "pick_speed", "kick_damage" };
    for (uint32_t i = 0; i < n; ) {
        uint32_t e = i; while (e < n && b[e] != '\n') e++;
        for (int k = 0; k < 3; k++) {
            uint32_t j = 0; while (keys[k][j] && i + j < e && b[i + j] == (uint8_t)keys[k][j]) j++;
            if (keys[k][j]) continue;
            uint32_t q = i + j; while (q < e && (b[q] == ' ' || b[q] == '\t' || b[q] == '=')) q++;
            float v = 0.f, d = 0.f; int any = 0;
            for (; q < e; q++) { if (b[q] >= '0' && b[q] <= '9') { any = 1; if (d > 0.f) { v += (float)(b[q] - '0') * d; d *= 0.1f; } else v = v * 10.f + (float)(b[q] - '0'); } else if (b[q] == '.' && d == 0.f) d = 0.1f; else break; }
            if (!any || v < 0.25f || v > 4.f) continue;
            if (k == 0) g_ckSpeed = v; else if (k == 1) g_kpSpeed = v; else g_ckDmgMul = v;
        }
        i = e + 1;
    }
}
static void ck_retime(uint8_t* base, uint32_t g, float k) {      // a loaded clip's times x k (k > 1 = slower)
    if (!gptr(g) || !(k > 0.f)) return;
    uint32_t ntr = X86_MEM32(g + 0x2Cu), tt = X86_MEM32(g + 0x30u), nev = X86_MEM32(g + 0x3Cu), ev = X86_MEM32(g + 0x40u);
    X86_MEMF32(g + 0x28u) = X86_MEMF32(g + 0x28u) * k;
    for (uint32_t t = 0; t < ntr && t < 600u; t++) { uint32_t nk = X86_MEM32(tt + 16u * t + 8u), ky = X86_MEM32(tt + 16u * t + 12u); if (!gptr(ky)) continue; for (uint32_t i = 0; i < nk && i < 100000u; i++) X86_MEMF32(ky + 12u * i) = X86_MEMF32(ky + 12u * i) * k; }
    if (gptr(ev)) for (uint32_t i = 0; i < nev && i < 1000u; i++) X86_MEMF32(ev + 12u * i) = X86_MEMF32(ev + 12u * i) * k;
}
static void ck_load(X86Context& ctx, uint8_t* base) {
    if (g_ckTried) return; g_ckTried = 1; ck_speeds();
    static uint8_t b[24 + CK_MAXF * 48 + 64]; uint32_t n = kit_file("mods\\turlin_chairkick.bin", b, sizeof(b));
    if (n == ~0u || n < 24u || b[0] != 'T' || b[1] != 'C' || b[2] != 'K' || b[3] != '1') { logs("chair kick: no mods\\turlin_chairkick.bin - the move is off\r\n"); flush_log(); return; }
    uint32_t nf; __builtin_memcpy(&nf, b + 4, 4); __builtin_memcpy(&g_ckKick, b + 8, 4); __builtin_memcpy(&g_ckRel, b + 12, 4); __builtin_memcpy(g_ckVoff, b + 16, 8);
    if (nf > CK_MAXF || 24u + nf * 48u > n) { logs("chair kick: turlin_chairkick.bin is cut short\r\n"); flush_log(); return; }
    { uint8_t* dst = (uint8_t*)g_ckT; for (uint32_t i = 0; i < nf * 48u; i++) dst[i] = b[24u + i]; }      // (a byte loop: no C library in this DLL)
    static const char* C[3] = { "male", "female", "brute" }; static const char* R[2] = { "attacker", "victim" }; uint32_t got = 0;
    for (int c = 0; c < 3; c++) for (int r = 0; r < 2; r++) {
        char nm[96]; const char* a = "mods\\turlin_chairkick_"; uint32_t k = 0; for (; a[k]; k++) nm[k] = a[k];
        for (uint32_t j = 0; C[c][j]; j++) nm[k++] = C[c][j]; nm[k++] = '_'; for (uint32_t j = 0; R[r][j]; j++) nm[k++] = R[r][j];
        nm[k++] = '.'; nm[k++] = 'n'; nm[k++] = 'a'; nm[k++] = 'd'; nm[k] = 0;
        g_ckClip[c][r] = ck_loadclip(ctx, base, nm); if (g_ckClip[c][r]) { got++; ck_retime(base, g_ckClip[c][r], 2.f / g_ckSpeed); }      // the files are at 2x
    }
    g_ckN = nf;
    logs("chair kick v137: speed x"); gl_logf(g_ckSpeed); logs(" (mods\\turlin_chairkit.txt kick_speed), path of "); logn(nf); logs(" frames (kick at "); logn(g_ckKick); logs(", chair let go at "); logn(g_ckRel); logs("), victim starts "); gl_logf(g_ckVoff[1]); logs(" m in front; "); logn(got); logs(" of 6 clips loaded\r\n"); flush_log();
}
static uint32_t ck_state(uint8_t* base, const char* name) {      // a motion's id by its name (the game's table at 0x4F3508)
    for (uint32_t id = 1; id < 420u; id++) {
        uint32_t s = X86_MEM32(0x4F3508u + 4u * id); if (!gptr(s)) continue;
        uint32_t j = 0; for (; name[j]; j++) { char c = (char)X86_MEM8(s + j), d = name[j]; if (c >= 'A' && c <= 'Z') c = (char)(c + 32); if (d >= 'A' && d <= 'Z') d = (char)(d + 32); if (c != d) break; }
        if (!name[j] && X86_MEM8(s + j) == 0) return id;
    }
    return 0;
}
static uint32_t ck_class(uint8_t* base, uint32_t actor) { uint32_t t = X86_MEM32(actor + 0x210u); return t == 2u ? 2u : (t == 1u ? 1u : 0u); }
static void ck_seen(uint8_t* base, uint32_t e) {      // every fighter (max health > 1), from the every-actor hook
    if (!gptr(e) || !(X86_MEMF32(e + 0x330u) > 1.f)) return;
    int fr = -1; for (int i = 0; i < 8; i++) { if (g_ckF[i] == e) return; if (fr < 0 && (!gptr(g_ckF[i]) || !(X86_MEMF32(g_ckF[i] + 0x330u) > 1.f))) fr = i; }
    if (fr >= 0) g_ckF[fr] = e;
}
// ---- the chair kit (v135) ----
// Alex on v134: "The chairs don't hold right, and once they've been held, they can't be picked up again. The chairs should also be
// able to be picked up by everyone, and not too heavy for anyone. Look in 2k17 for the animations for picking up and holding the
// chairs, this is super important. Once the chairs are used, they should be able to be used over and over without being broken or
// exhausted" + "This animation is choppy, and needs to be like twice as fast".
// The game's own carrying (weight classes, the overhead hold, breaking, a weapon's wear) is left out of it altogether: a chair is an
// inert stage object ('turchaire', as the steel fists' gloves: 2e9 health) that the ENGINE moves.
//  * LEFT BUMPER near a loose chair (any body class): WWE 2K17's pick-up (15210, 1.5x) as a held reaction state; at the frame the
//    hand is lowest the chair goes to the RIGHT hand (its pose in the hand = 2K17's own grip, from the chair move's first frame).
//  * held: the chair rides the hand's skin matrix every frame; the fighter's arms take 2K17's armed stance for the chair (15250 /
//    0010): his own Stand / Walk / Run / Turn / Strafe clips get a hybrid copy whose arm tracks are that stance (track-table surgery,
//    no keys copied), put back when the chair leaves his hand. Attacks stay his own - the chair swings with the arm.
//  * LEFT BUMPER while holding: an opponent in reach (not for brutes) -> the throw and kick, now at 2x (clips rebuilt at twice the
//    speed, the chair's path read at 60 table frames a second and blended between frames: it was stepped at 30); otherwise the
//    chair is put down. After the kick the chair is a loose physics object again and can be picked up at once, for ever.
struct KitC { uint32_t hand; float bind[3]; float K[12]; uint32_t narm, grab, plen; float reach; uint32_t ab[60]; int16_t aq[60][4]; };
struct KChair { uint32_t obj, state, holder, t0, cls; float from[16]; };      // 0 loose, 1 in the hand, 2 pick-up before the grab, 5 easing into the hand, 3 in the move, 4 flying
struct KSwap { uint32_t ent, old, hyb; };
struct KPick { uint32_t on, actor, ent, old, clip, t0, cls; };
static KitC g_kit[3]; static uint32_t g_kitOk = 0, g_kitTried = 0, g_kpick[3], g_kconv[3];
static KChair g_kc[4]; static uint32_t g_kcn = 0;
static KSwap g_ksw[4][16]; static KPick g_kp;
static uint32_t g_khS[64], g_khH[64], g_khC[64], g_khN = 0;      // hybrid clips made: source, hybrid, class
static void kit_arms_off(uint8_t* base, int slot) {
    for (int i = 0; i < 16; i++) { KSwap& s = g_ksw[slot][i]; if (s.ent && s.hyb && X86_MEM32(s.ent + 4u) == s.hyb) X86_MEM32(s.ent + 4u) = s.old; s.ent = s.old = s.hyb = 0; }
}
static void kit_reset(uint8_t* base) {      // a new stage load
    for (int c = 0; c < 4; c++) kit_arms_off(base, c);
    if (g_kp.on && g_kp.ent && X86_MEM32(g_kp.ent + 4u) == g_kp.clip) X86_MEM32(g_kp.ent + 4u) = g_kp.old;
    g_kp.on = 0; g_kcn = 0;
}
static void kit_register(uint8_t* base, uint32_t obj, const char* nm) {
    for (uint32_t i = 0; i < g_kcn; i++) if (g_kc[i].obj == obj) return;
    if (g_kcn < 4u) { KChair& c = g_kc[g_kcn++]; c.obj = obj; c.state = 0; c.holder = 0; c.t0 = 0; c.cls = 0; logs("chair kit: chair "); logn(g_kcn); logs(" = "); logx(obj); logs(" ("); logs(nm); logs(")\r\n"); flush_log(); }
}
static void ck_register(uint8_t* base, uint32_t obj, const char* nm) {      // the stage-object hook: a 'turchairw' holder
    bool meter = sh_has(nm, "turchairm"), kit = sh_has(nm, "turchaire");      // v134: a parking-meter-style chair; v135: a chair kit chair
    if ((!sh_has(nm, "turchairw") && !meter && !kit) || g_shOn) return;      // v132: not the piece its own break spawns
    uint32_t now = X86_MEM32(CLOCK);
    if (!g_ckRegClock || now < g_ckRegClock || now - g_ckRegClock > 3000u) { for (int i = 0; i < 4; i++) g_ckHold[i] = 0; g_ckWn = 0; kit_reset(base); }      // a new stage load
    g_ckRegClock = now ? now : 1u;
    if (kit) { kit_register(base, obj, nm); return; }
    if (meter) {
        for (uint32_t i = 0; i < g_ckWn; i++) if (g_ckW[i] == obj) return;
        if (g_ckWn < 8u) { g_ckW[g_ckWn++] = obj; logs("chair kick: hand-weapon chair "); logs(nm); logs(" = "); logx(obj); logs("\r\n"); flush_log(); }
        return;
    }
    for (int i = 0; i < 4; i++) if (g_ckHold[i] == obj) return;
    for (int i = 0; i < 4; i++) if (!g_ckHold[i]) { g_ckHold[i] = obj; g_ckHoldT[i] = 0; logs("chair kick: weapon chair "); logs(nm); logs(" = "); logx(obj); logs("\r\n"); flush_log(); return; }
}
static uint32_t g_ckLooseClock = 0;
static void ck_loose_(X86Context& ctx, uint8_t* base);
static void ck_loose(X86Context& ctx, uint8_t* base) { ck_loose_(ctx, base); g_ckLooseClock = X86_MEM32(CLOCK); }
static void ck_loose_(X86Context& ctx, uint8_t* base) {      // 1.5 s after the stage's objects came up: each holder breaks, its piece = the chair
    uint32_t now = X86_MEM32(CLOCK), any = 0;
    for (int i = 0; i < 4; i++) {
        uint32_t o = g_ckHold[i]; if (!o) continue;
        if (now == g_ckLooseClock) continue;
        if (++g_ckHoldT[i] < 90u) continue;      // v132: 90 game frames with a fighter about
        g_ckHold[i] = 0;
        if (!gptr(o) || !gptr(X86_MEM32(o + 408u))) { logs("chair kick: the weapon chair's holder is gone\r\n"); flush_log(); continue; }
        char nm[48]; sh_name(base, sh_model(base, o), nm); if (!sh_has(nm, "turchairw")) { logs("chair kick: the holder is something else now ("); logs(nm); logs(")\r\n"); flush_log(); continue; }
        logs("chair kick: breaking the holder "); logx(o); logs(" flags672 "); logx(X86_MEM32(o + 672u)); logs("\r\n"); flush_log();
        g_shOn = 1; g_shN = 0;
        for (int q = 0; q < 2 && g_shN == 0; q++) { uint32_t b5[5] = { 12u, 0, 0, 0, 0 }; gcall(ctx, base, sub_000A65E0, 0, o, b5, 5); }
        g_shOn = 0; uint32_t n = g_shN;
        for (uint32_t k = 0; k < n; k++) if (g_ckWn < 8u && gptr(g_shP[k])) g_ckW[g_ckWn++] = g_shP[k];
        g_shN = 0;
        any = 1; logs("chair kick: the chair is loose ("); logn(n); logs(" piece(s) - pick it up like a pipe)\r\n"); flush_log();
    }
}
static bool ck_is_chair(uint8_t* base, uint32_t lo) {
    if (!gptr(lo)) return false;
    for (uint32_t i = 0; i < g_ckWn; i++) if (g_ckW[i] == lo) return true;
    char cn[48]; sh_name(base, sh_model(base, lo), cn); return sh_has(cn, "turchair");
}
static void ck_react(X86Context& ctx, uint8_t* base, uint32_t who, uint32_t from, uint32_t motion, int tell) {      // a real hit-reaction state
    uint32_t vc = X86_MEM32(who + 0x3ECu); if (!gptr(vc) || !gptr(X86_MEM32(vc))) return;
    uint32_t pt = g_ckmem + 0x20u; X86_MEMF32(pt) = X86_MEMF32(who + 0xC0u); X86_MEMF32(pt + 4u) = X86_MEMF32(who + 0xC4u); X86_MEMF32(pt + 8u) = X86_MEMF32(who + 0xC8u) + 1.2f;
    uint32_t r[8] = { motion, pt, 1u, 0x3F800000u, 0u, X86_MEM32(from + 0x34u), 0u, 0u };
    gcall(ctx, base, 0, X86_MEM32(X86_MEM32(vc) + 0x94u), vc, r, 8);
    if (tell) { uint32_t h[3] = { who, from, 1u }; gcall(ctx, base, sub_0003B510, 0, 0, h, 3); }
}
static uint32_t ck_motion(uint8_t* base, uint32_t actor) { uint32_t a = anim_of(base, actor); return gptr(a) ? X86_MEM32(a + 0x44u) : 0xFFFFFFFFu; }
static void ck_unswap(uint8_t* base) {
    if (g_ck.entA && g_ck.oldA && X86_MEM32(g_ck.entA + 4u) == g_ck.clipA) X86_MEM32(g_ck.entA + 4u) = g_ck.oldA;
    if (g_ck.entV && g_ck.oldV && X86_MEM32(g_ck.entV + 4u) == g_ck.clipV) X86_MEM32(g_ck.entV + 4u) = g_ck.oldV;
    g_ck.entA = g_ck.oldA = g_ck.entV = g_ck.oldV = 0;
}
static void ck_free_chair(X86Context& ctx, uint8_t* base) {      // off the held layer, dynamic, woken (as the gloves fall off)
    uint32_t o = g_ck.chair; if (g_ck.freed || !gptr(o) || !gptr(X86_MEM32(o + 408u))) return; g_ck.freed = 1;
    uint32_t m1[1] = { o + 144u }; gcall(ctx, base, 0, 0x000563F0u, o, m1, 1);
    gcall(ctx, base, 0, 0x000AC170u, o, 0, 0);
    uint32_t z2[1] = { 0 }; gcall(ctx, base, 0, 0x00056810u, o, z2, 1);
    gcall(ctx, base, 0, 0x00052EB0u, o, 0, 0);
    for (uint32_t i = 0; i < g_kcn; i++) if (g_kc[i].obj == o) { g_kc[i].state = 4u; g_kc[i].t0 = X86_MEM32(CLOCK); g_kc[i].holder = 0; }
}
static void ck_chair_at(X86Context& ctx, uint8_t* base, float tf) {      // table frame tf (blended) in the move frame g_ck.A -> the chair
    uint32_t o = g_ck.chair; if (!gptr(o) || !gptr(X86_MEM32(o + 408u)) || !g_ckmem || !g_ckN) return;
    if (tf < 0.f) tf = 0.f; uint32_t f = (uint32_t)tf; if (f >= g_ckN) f = g_ckN - 1u;
    uint32_t f1 = f + 1u < g_ckN ? f + 1u : f; float fr = tf - (float)f; if (fr < 0.f || f1 == f) fr = 0.f; if (fr > 1.f) fr = 1.f;
    float Tb[12]; for (int i = 0; i < 12; i++) Tb[i] = g_ckT[f][i] + (g_ckT[f1][i] - g_ckT[f][i]) * fr;
    const float* T = Tb; const float* A = g_ck.A; uint32_t M = g_ckmem + 0x40u;
    for (int r = 0; r < 4; r++) {      // rows 0-2: the chair's axes, row 3: its place; each = a move-frame vector through A (rows 0-2 axes, 3 origin)
        float v0 = T[3 * r], v1 = T[3 * r + 1], v2 = T[3 * r + 2];
        for (int c = 0; c < 3; c++) X86_MEMF32(M + 16u * (uint32_t)r + 4u * (uint32_t)c) = v0 * A[c] + v1 * A[3 + c] + v2 * A[6 + c] + (r == 3 ? A[9 + c] : 0.f);
        X86_MEMF32(M + 16u * (uint32_t)r + 12u) = r == 3 ? 1.f : 0.f;
    }
    sf_place(ctx, base, o, M);
}
static void ck_face(X86Context& ctx, uint8_t* base, uint32_t actor, const float* dir) {
    uint32_t at = g_ckmem + 0x10u, ctl = X86_MEM32(actor + 0x3ECu);
    X86_MEMF32(at) = dir[0]; X86_MEMF32(at + 4u) = dir[1]; X86_MEMF32(at + 8u) = 0.f;
    uint32_t a[1] = { at }; gcall(ctx, base, sub_0004CFE0, 0, actor, a, 1);
    if (gptr(ctl)) { X86_MEMF32(ctl + 0x460u) = dir[0]; X86_MEMF32(ctl + 0x464u) = dir[1]; X86_MEMF32(ctl + 0x468u) = 0.f; }
}
static bool ck_start(X86Context& ctx, uint8_t* base, uint32_t owner, uint32_t actor, uint32_t lo) {
    g_ckWhy = 0; ck_load(ctx, base); if (!g_ckN) return false;
    if (!g_ckmem) g_ckmem = guest_malloc(ctx, base, 0x100u); if (!g_ckmem) return false;
    if (g_ck.phase) { logs("chair kick: one is already going\r\n"); return false; }
    float pa[3] = { X86_MEMF32(actor + 0xC0u), X86_MEMF32(actor + 0xC4u), X86_MEMF32(actor + 0xC8u) };
    uint32_t vic = 0; float best = CK_REACH * CK_REACH;
    for (int i = 0; i < 8; i++) { uint32_t e = g_ckF[i]; if (!gptr(e) || e == actor || !(X86_MEMF32(e + 0x330u) > 1.f) || !(X86_MEMF32(e + 0x32Cu) > 1.f)) continue;
        float dx = X86_MEMF32(e + 0xC0u) - pa[0], dy = X86_MEMF32(e + 0xC4u) - pa[1], dz = X86_MEMF32(e + 0xC8u) - pa[2]; if (dz > 1.2f || dz < -1.2f) continue;
        float d2 = dx * dx + dy * dy; if (d2 < best && d2 > 0.04f) { best = d2; vic = e; } }
    if (!vic) { logs("chair kick: left bumper with the chair, but no opponent within "); gl_logf(CK_REACH); logs(" m on the same level\r\n"); flush_log(); g_ckWhy = 1; return false; }
    { uint32_t vc = X86_MEM32(vic + 0x3ECu);
      if (gptr(vc) && (X86_MEM8(vc + 0x18u) == 0x16u || (X86_MEM32(vc + 0x28u) & 0x100u))) { g_ckWhy = 2; logs("chair kick: the opponent is blocking - no throw (controller state "); logn(X86_MEM8(vc + 0x18u)); logs(")\r\n"); flush_log(); return false; } }
    g_ckWhy = 0;
    uint32_t ca = ck_class(base, actor), cv = ck_class(base, vic), clipA = g_ckClip[ca][0], clipV = g_ckClip[cv][1];
    logs("chair kick: "); logstr(base, actor + 212u); logs(" (body type "); logn(X86_MEM32(actor + 0x210u)); logs(" -> class "); logn(ca); logs(") on "); logstr(base, vic + 212u); logs(" (body type "); logn(X86_MEM32(vic + 0x210u)); logs(" -> class "); logn(cv); logs("), "); gl_logf(__builtin_sqrtf(best)); logs(" m apart\r\n");
    if (!clipA || !clipV) { logs("chair kick: a clip is missing - not started\r\n"); flush_log(); return false; }
    // the carry ends, the chair stays ours (keyframed, held layer)
    if (owner) {      // v135: a chair kit chair (owner 0) is the engine's already
    uint32_t ovt = X86_MEM32(lo), f112 = gptr(ovt) ? X86_MEM32(ovt + 112u) : 0;
    if (f112) { uint32_t z1[1] = { 0 }; gcall(ctx, base, 0, f112, lo, z1, 1); }
    sf_hold(ctx, base, lo);
    X86_MEM32(lo + 60u) &= 0x7FFFFFFFu;
    X86_MEM32(owner + 0xF8u) = 0; X86_MEM32(owner + 0xFCu) = 0;
    uint32_t mdl = X86_MEM32(actor + 460u), lay = gptr(mdl) ? X86_MEM32(mdl + 184u) : 0;
    if (gptr(lay)) { uint32_t z0[1] = { 0 }; gcall(ctx, base, 0, 0x0020D110u, lay, z0, 1); }
    uint32_t vt = X86_MEM32(owner), setst = gptr(vt) ? X86_MEM32(vt + 20u) : 0;
    if (setst) { uint32_t s2[1] = { 2 }; gcall(ctx, base, 0, setst, owner, s2, 1); }
    X86_MEM32(owner + 0x100u) = 0;
    }
    // the move frame: x right, y towards the victim, z up, origin = the attacker
    float inv = 1.f / __builtin_sqrtf(best), fy[2] = { (X86_MEMF32(vic + 0xC0u) - pa[0]) * inv, (X86_MEMF32(vic + 0xC4u) - pa[1]) * inv };
    float* A = g_ck.A; A[0] = fy[1]; A[1] = -fy[0]; A[2] = 0.f; A[3] = fy[0]; A[4] = fy[1]; A[5] = 0.f; A[6] = 0.f; A[7] = 0.f; A[8] = 1.f; A[9] = pa[0]; A[10] = pa[1]; A[11] = pa[2];
    ck_face(ctx, base, actor, fy);
    float pv[3] = { X86_MEMF32(vic + 0xC0u), X86_MEMF32(vic + 0xC4u), X86_MEMF32(vic + 0xC8u) };
    float want[3] = { pa[0] + g_ckVoff[0] * A[0] + g_ckVoff[1] * A[3], pa[1] + g_ckVoff[0] * A[1] + g_ckVoff[1] * A[4], pv[2] };
    float d[3] = { want[0] - pv[0], want[1] - pv[1], 0.f };
    uint32_t moved = pym_shift_actor(base, vic, pv, d);
    ck_face(ctx, base, vic, fy);
    logs("chair kick: victim moved "); gl_logf(__builtin_sqrtf(d[0] * d[0] + d[1] * d[1])); logs(" m to his mark ("); logn(moved); logs(" places)\r\n");
    // the two clips
    static const char* SA[3] = { "HitReactMedium", "HitReactLight", "HitReactBackMed" }; static const char* SV[3] = { "HitReactLarge", "HitReactBackLarge", "HitReactUp" };
    uint32_t stA = 0, stV = 0, eA = 0, eV = 0;
    for (int i = 0; i < 3 && !eA; i++) { stA = ck_state(base, SA[i]); eA = stA ? sf_entry(base, actor, stA) : 0; }
    for (int i = 0; i < 3 && !eV; i++) { stV = ck_state(base, SV[i]); eV = stV ? sf_entry(base, vic, stV) : 0; }
    g_ck.att = actor; g_ck.vic = vic; g_ck.chair = lo; g_ck.t0 = X86_MEM32(CLOCK); g_ck.hit = 0; g_ck.freed = 0; g_ck.last = 0xFFFFFFFFu; g_ck.clipA = clipA; g_ck.clipV = clipV; g_ck.phase = 1; g_ck.stA = stA; g_ck.stV = stV; g_ck.logn = 0; g_ck.fy[0] = fy[0]; g_ck.fy[1] = fy[1];
    uint32_t rA = 0xFFFFFFFFu, rV = 0xFFFFFFFFu;
    if (eA) { g_ck.entA = eA; g_ck.oldA = X86_MEM32(eA + 4u); X86_MEM32(eA + 4u) = clipA; ck_react(ctx, base, actor, vic, stA, 0); rA = ck_motion(base, actor); if (rA != stA) { call_play(ctx, base, actor, stA); } }
    if (eV) { g_ck.entV = eV; g_ck.oldV = X86_MEM32(eV + 4u); X86_MEM32(eV + 4u) = clipV; ck_react(ctx, base, vic, actor, stV, 1); rV = ck_motion(base, vic); if (rV != stV) { call_play(ctx, base, vic, stV); } }
    ck_face(ctx, base, actor, fy); ck_face(ctx, base, vic, fy);      // a reaction may have turned them
    logs("chair kick: attacker put in reaction "); logn(stA); logs(eA ? " - his motion right after: " : " - NONE in his set, motion: "); logn(rA); logs("; victim in reaction "); logn(stV); logs(eV ? " - his motion right after: " : " - NONE in his set, motion: "); logn(rV); logs("\r\n"); flush_log();
    ck_chair_at(ctx, base, 0.f);
    return true;
}
static uint32_t k_u32(const uint8_t* q) { uint32_t v; __builtin_memcpy(&v, q, 4); return v; }
static float k_f32(const uint8_t* q) { float v; __builtin_memcpy(&v, q, 4); return v; }
static void kit_load(X86Context& ctx, uint8_t* base) {
    if (g_kitTried) return; g_kitTried = 1; ck_speeds();
    static uint8_t b[8192]; uint32_t n = kit_file("mods\\turlin_chairkit.bin", b, sizeof(b));      // v136: room to spare (a file that fills the buffer reads as "too big")
    if (n == ~0u || n < 16u + 3u * 1024u || b[0] != 'T' || b[1] != 'C' || b[2] != 'K' || b[3] != '2') { logs("chair kit: no mods\\turlin_chairkit.bin - chairs stay where they are\r\n"); flush_log(); return; }
    static const char* C[3] = { "mods\\turlin_chairpick_male.nad", "mods\\turlin_chairpick_female.nad", "mods\\turlin_chairpick_brute.nad" }; uint32_t got = 0;
    for (int c = 0; c < 3; c++) {
        const uint8_t* q = b + 16 + c * 1024; KitC& k = g_kit[c];
        k.hand = k_u32(q); for (int i = 0; i < 3; i++) k.bind[i] = k_f32(q + 4 + 4 * i); for (int i = 0; i < 12; i++) k.K[i] = k_f32(q + 16 + 4 * i);
        k.narm = k_u32(q + 64); if (k.narm > 60u) k.narm = 60u; k.grab = k_u32(q + 68); k.reach = k_f32(q + 72); k.plen = k_u32(q + 76);
        for (uint32_t a = 0; a < k.narm; a++) { k.ab[a] = k_u32(q + 96 + 12 * a); for (int j = 0; j < 4; j++) { int16_t v; __builtin_memcpy(&v, q + 100 + 12 * a + 2 * j, 2); k.aq[a][j] = v; } }
        g_kpick[c] = ck_loadclip(ctx, base, C[c]); if (g_kpick[c]) { got++; ck_retime(base, g_kpick[c], 1.5f / g_kpSpeed); }
        k.grab = (uint32_t)((float)k.grab * 1.5f / g_kpSpeed + 0.5f); k.plen = (uint32_t)((float)k.plen * 1.5f / g_kpSpeed + 0.5f);
    }
    g_kitOk = 1;
    logs("chair kit v135: hold data for 3 body classes ("); logn(g_kit[0].narm); logs(" / "); logn(g_kit[1].narm); logs(" / "); logn(g_kit[2].narm); logs(" arm bones), "); logn(got); logs(" of 3 pick-up clips, grab at frame "); logn(g_kit[0].grab); logs(" of "); logn(g_kit[0].plen); logs("\r\n"); flush_log();
}
static bool kit_ok(uint8_t* base, KChair& c) {
    if (!gptr(c.obj) || !gptr(X86_MEM32(c.obj + 408u))) return false;
    char nm[48]; sh_name(base, sh_model(base, c.obj), nm); return sh_has(nm, "turchaire");
}
// a copy of a clip whose arm rotation tracks are the chair stance (header + track table only: every other track keeps the source's keys)
static uint32_t kit_hybrid(X86Context& ctx, uint8_t* base, uint32_t clip, uint32_t cls) {
    for (uint32_t i = 0; i < g_khN; i++) { if (g_khH[i] == clip) return 0; if (g_khS[i] == clip && g_khC[i] == cls) return g_khH[i]; }      // (a hybrid itself: leave it)
    if (!gptr(clip) || g_khN >= 64u) return 0;
    uint32_t ntr = X86_MEM32(clip + 0x2Cu), tt = X86_MEM32(clip + 0x30u); if (!gptr(tt) || !ntr || ntr > 600u) return 0;
    KitC& k = g_kit[cls]; float len = X86_MEMF32(clip + 0x28u); if (!(len > 0.f) || !k.narm) return 0;
    uint32_t g = guest_malloc(ctx, base, 0x50u + 16u * (ntr + k.narm) + 24u * k.narm + 48u); if (!g) return 0; g = (g + 15u) & ~15u;
    for (uint32_t i = 0; i < 0x50u; i += 4u) X86_MEM32(g + i) = X86_MEM32(clip + i);
    uint32_t T = g + 0x50u, KY = T + 16u * (ntr + k.narm), no = 0, ai = 0;
    for (uint32_t a = 0; a < k.narm; a++) for (uint32_t e = 0; e < 2u; e++) {
        uint32_t q = KY + 24u * a + 12u * e; X86_MEMF32(q) = e ? len : 0.f;
        for (uint32_t j = 0; j < 4u; j++) X86_MEM16(q + 4u + 2u * j) = (uint16_t)k.aq[a][j];
    }
    auto arm = [&](uint32_t a) { uint32_t d = T + 16u * no++; X86_MEM32(d) = k.ab[a]; X86_MEM32(d + 4u) = 0u; X86_MEM32(d + 8u) = 2u; X86_MEM32(d + 12u) = KY + 24u * a; };
    for (uint32_t t = 0; t < ntr; t++) {
        uint32_t s = tt + 16u * t, bone = X86_MEM32(s), ch = X86_MEM32(s + 4u);
        while (ai < k.narm && k.ab[ai] < bone) arm(ai++);
        if (ai < k.narm && k.ab[ai] == bone) { arm(ai++); if (ch == 0u) continue; }      // replaces the source's rotation track for that bone
        uint32_t d = T + 16u * no++; for (uint32_t i = 0; i < 16u; i += 4u) X86_MEM32(d + i) = X86_MEM32(s + i);
    }
    while (ai < k.narm) arm(ai++);
    X86_MEM32(g + 0x2Cu) = no; X86_MEM32(g + 0x30u) = T;
    g_khS[g_khN] = clip; g_khH[g_khN] = g; g_khC[g_khN] = cls; g_khN++;
    return g;
}
static void kit_arms_on(X86Context& ctx, uint8_t* base, int slot, uint32_t actor, uint32_t cls) {
    static const char* ST[12] = { "Stand", "Walk", "Run", "Turn180", "StrafeLeft", "StrafeRight", "StrafeBack", "StandToRun", "StandToRunLeft", "StandToRunRight", "StandToRunBack", "RunLand" };
    kit_arms_off(base, slot); uint32_t n = 0;
    for (int i = 0; i < 12; i++) {
        uint32_t st = ck_state(base, ST[i]), ent = st ? sf_entry(base, actor, st) : 0; if (!ent) continue;
        uint32_t old = X86_MEM32(ent + 4u), h = kit_hybrid(ctx, base, old, cls); if (!h) continue;
        g_ksw[slot][n].ent = ent; g_ksw[slot][n].old = old; g_ksw[slot][n].hyb = h; X86_MEM32(ent + 4u) = h; n++;
    }
    logs("chair kit: the chair stance on "); logn(n); logs(" of his standing / moving clips\r\n");
}
// the hand bone's skin matrix as an object matrix (rows: axes, place), as the steel fists read theirs
static bool kit_hand(X86Context& ctx, uint8_t* base, uint32_t actor, uint32_t cls, float* o) {
    if (!g_gmem) g_gmem = guest_malloc(ctx, base, 0x100u); if (!g_gmem) return false;
    uint32_t model = sf_pose_update(ctx, base, actor); if (!model) return false;
    KitC& k = g_kit[cls]; uint32_t S = X86_MEM32(model + 0x64u) + 64u * k.hand;
    float m[16]; for (int i = 0; i < 16; i++) m[i] = X86_MEMF32(S + 4u * (uint32_t)i);
    float bp[3]; sf_bonepos(base, model, k.hand, bp); const float* x = k.bind;
    if (!g_kconv[cls]) {
        float r[3], c[3], er = 0.f, ec = 0.f;
        for (int i = 0; i < 3; i++) { r[i] = x[0] * m[i] + x[1] * m[4 + i] + x[2] * m[8 + i] + m[12 + i]; c[i] = x[0] * m[4 * i] + x[1] * m[4 * i + 1] + x[2] * m[4 * i + 2] + m[4 * i + 3]; er += (r[i] - bp[i]) * (r[i] - bp[i]); ec += (c[i] - bp[i]) * (c[i] - bp[i]); }
        er = __builtin_sqrtf(er); ec = __builtin_sqrtf(ec);
        g_kconv[cls] = er <= ec ? (er < 0.3f ? 1u : 3u) : (ec < 0.3f ? 2u : 3u);
        logs("chair kit: hand skin check (class "); logn(cls); logs(", bone "); logn(k.hand); logs(") - rows off by "); gl_logf(er); logs(" m, columns off by "); gl_logf(ec); logs(" m -> ");
        logs(g_kconv[cls] == 1 ? "rows\r\n" : g_kconv[cls] == 2 ? "columns\r\n" : "neither: the chair follows the hand bone with the fighter's turn\r\n"); flush_log();
    }
    if (g_kconv[cls] == 1) for (int i = 0; i < 16; i++) o[i] = m[i];
    else if (g_kconv[cls] == 2) { for (int r = 0; r < 3; r++) for (int c = 0; c < 3; c++) o[4 * r + c] = m[4 * c + r]; for (int c = 0; c < 3; c++) o[12 + c] = m[4 * c + 3]; }
    else { for (int r = 0; r < 3; r++) for (int c = 0; c < 3; c++) o[4 * r + c] = X86_MEMF32(actor + 0x90u + 16u * (uint32_t)r + 4u * (uint32_t)c);
        for (int c = 0; c < 3; c++) o[12 + c] = bp[c] - (x[0] * o[c] + x[1] * o[4 + c] + x[2] * o[8 + c]); }
    o[3] = o[7] = o[11] = 0.f; o[15] = 1.f;
    return true;
}
static void kit_on_hand(X86Context& ctx, uint8_t* base, KChair& c, float blend) {
    float o[16], r[16]; if (!g_ckmem || !kit_hand(ctx, base, c.holder, c.cls, o)) return;
    const float* K = g_kit[c.cls].K;
    for (int a = 0; a < 3; a++) { for (int j = 0; j < 3; j++) r[4 * a + j] = K[3 * a] * o[j] + K[3 * a + 1] * o[4 + j] + K[3 * a + 2] * o[8 + j]; r[4 * a + 3] = 0.f; }
    for (int j = 0; j < 3; j++) r[12 + j] = K[9] * o[j] + K[10] * o[4 + j] + K[11] * o[8 + j] + o[12 + j];
    r[15] = 1.f;
    if (blend < 1.f) for (int i = 0; i < 15; i++) r[i] = c.from[i] + (r[i] - c.from[i]) * blend;
    for (int i = 0; i < 16; i++) { if (!(r[i] == r[i]) || r[i] > 1.0e5f || r[i] < -1.0e5f) return; }      // never a bad matrix
    uint32_t M = g_ckmem + 0x40u; for (int i = 0; i < 16; i++) X86_MEMF32(M + 4u * (uint32_t)i) = r[i];
    sf_place(ctx, base, c.obj, M);
}
static void kit_release(X86Context& ctx, uint8_t* base, int ci, const char* why) {      // dynamic again, where it is
    KChair& c = g_kc[ci]; uint32_t o = c.obj;
    if (kit_ok(base, c)) { uint32_t m1[1] = { o + 144u }; gcall(ctx, base, 0, 0x000563F0u, o, m1, 1); gcall(ctx, base, 0, 0x000AC170u, o, 0, 0); uint32_t z2[1] = { 0 }; gcall(ctx, base, 0, 0x00056810u, o, z2, 1); gcall(ctx, base, 0, 0x00052EB0u, o, 0, 0); }
    kit_arms_off(base, ci); c.holder = 0; c.state = 4; c.t0 = X86_MEM32(CLOCK);
    logs("chair kit: chair "); logn((uint32_t)ci + 1u); logs(" let go ("); logs(why); logs(")\r\n"); flush_log();
}
static bool kit_pick(X86Context& ctx, uint8_t* base, uint32_t actor, int ci) {
    KChair& c = g_kc[ci]; uint32_t cls = ck_class(base, actor); if (g_kp.on) return false;
    if (!g_ckmem) g_ckmem = guest_malloc(ctx, base, 0x100u); if (!g_ckmem) return false;
    float pc[3], pa[3] = { X86_MEMF32(actor + 0xC0u), X86_MEMF32(actor + 0xC4u), X86_MEMF32(actor + 0xC8u) }; if (!gl_pos(base, c.obj, pc)) return false;
    float dx = pc[0] - pa[0], dy = pc[1] - pa[1], d = __builtin_sqrtf(dx * dx + dy * dy), dir[2] = { X86_MEMF32(actor + 0xA0u), X86_MEMF32(actor + 0xA4u) };
    if (d > 0.08f) { dir[0] = dx / d; dir[1] = dy / d; }
    ck_face(ctx, base, actor, dir);
    float reach = g_kit[cls].reach; uint32_t moved = 0;
    if (d > reach + 0.05f) { float mv = d - reach, dd[3] = { dir[0] * mv, dir[1] * mv, 0.f }; moved = pym_shift_actor(base, actor, pa, dd); }
    for (int i = 0; i < 16; i++) c.from[i] = X86_MEMF32(c.obj + 144u + 4u * (uint32_t)i);
    c.state = 2; c.holder = actor; c.cls = cls; c.t0 = X86_MEM32(CLOCK);
    uint32_t st = 0, ent = 0, clip = g_kpick[cls], got = 0xFFFFFFFFu;
    if (clip) {      // the pick-up as a held reaction state (a clip only played is walked out of at once)
        static const char* SA[3] = { "HitReactMedium", "HitReactLight", "HitReactBackMed" };
        for (int i = 0; i < 3 && !ent; i++) { st = ck_state(base, SA[i]); ent = st ? sf_entry(base, actor, st) : 0; }
        if (ent) {
            uint32_t from = actor; for (int i = 0; i < 8; i++) { uint32_t e = g_ckF[i]; if (gptr(e) && e != actor && X86_MEMF32(e + 0x330u) > 1.f) { from = e; break; } }
            g_kp.on = 1; g_kp.actor = actor; g_kp.ent = ent; g_kp.old = X86_MEM32(ent + 4u); g_kp.clip = clip; g_kp.t0 = c.t0; g_kp.cls = cls;
            X86_MEM32(ent + 4u) = clip; ck_react(ctx, base, actor, from, st, 0); got = ck_motion(base, actor); if (got != st) call_play(ctx, base, actor, st);
            ck_face(ctx, base, actor, dir);
        }
    }
    kit_arms_on(ctx, base, ci, actor, cls);
    logs("chair kit:"); logstr(base, actor + 212u); logs(" (class "); logn(cls); logs(") picks up chair "); logn((uint32_t)ci + 1u); logs(" from "); gl_logf(d); logs(" m (moved up: "); logn(moved); logs("), pick-up state "); logn(st); logs(", motion right after "); logn(got); logs("\r\n"); flush_log();
    return true;
}
static void kit_tick(X86Context& ctx, uint8_t* base, uint32_t e) {
    if (!g_kcn || !g_kitOk) return; uint32_t now = X86_MEM32(CLOCK);
    if (g_kp.on && e == g_kp.actor) { uint32_t dt = now - g_kp.t0;
        if (now < g_kp.t0 || dt > g_kit[g_kp.cls].plen * 1000u / 30u + 100u) { if (g_kp.ent && X86_MEM32(g_kp.ent + 4u) == g_kp.clip) X86_MEM32(g_kp.ent + 4u) = g_kp.old; g_kp.on = 0; } }
    for (uint32_t i = 0; i < g_kcn; i++) { KChair& c = g_kc[i];
        if (c.state == 4u) { if (now < c.t0 || now - c.t0 > 1500u) c.state = 0; continue; }
        if (c.holder != e || !c.holder) continue;
        if (!kit_ok(base, c)) { kit_arms_off(base, (int)i); c.holder = 0; c.state = 0; continue; }
        if (!(X86_MEMF32(e + 0x32Cu) > 0.f)) { kit_release(ctx, base, (int)i, "its holder is down"); continue; }
        uint32_t dt = now - c.t0;
        if (c.state == 2u) { if (now < c.t0 || dt >= g_kit[c.cls].grab * 1000u / 30u) { sf_hold(ctx, base, c.obj); c.state = 5u; c.t0 = now; kit_on_hand(ctx, base, c, 0.f); } }
        else if (c.state == 5u) { float b = (float)dt / 130.f; if (b >= 1.f || now < c.t0) { c.state = 1u; b = 1.f; } kit_on_hand(ctx, base, c, b); }
        else if (c.state == 1u) kit_on_hand(ctx, base, c, 1.f);
    }
}
static bool ck_start(X86Context& ctx, uint8_t* base, uint32_t owner, uint32_t actor, uint32_t lo);
static bool kit_lb(X86Context& ctx, uint8_t* base, uint32_t actor) {      // the left bumper: true = it was about a chair
    kit_load(ctx, base); if (!g_kitOk || !g_kcn) return false;
    if (g_ck.phase && (actor == g_ck.att || actor == g_ck.vic)) return true;
    if (g_kp.on && g_kp.actor == actor) return true;
    for (uint32_t i = 0; i < g_kcn; i++) { KChair& c = g_kc[i]; if (c.holder != actor) continue;
        if (c.state != 1u) return true;      // still coming up
        if (g_ck.phase) return true;
        if (ck_class(base, actor) != 2u && ck_start(ctx, base, 0u, actor, c.obj)) { kit_arms_off(base, (int)i); c.holder = 0; c.state = 3u; c.t0 = X86_MEM32(CLOCK); logs("chair kit: chair "); logn(i + 1u); logs(" goes into the throw and kick\r\n"); flush_log(); }
        else if (g_ckWhy == 2u) { g_ckWhy = 0; }      // v138: he blocks - nothing happens, the chair stays in the hand
        else kit_release(ctx, base, (int)i, "put down: left bumper with nobody in reach");
        return true;
    }
    float pa[3] = { X86_MEMF32(actor + 0xC0u), X86_MEMF32(actor + 0xC4u), X86_MEMF32(actor + 0xC8u) }; int best = -1; float bd = 2.0f * 2.0f;
    for (uint32_t i = 0; i < g_kcn; i++) { KChair& c = g_kc[i]; float pc[3]; if (c.state != 0u || !kit_ok(base, c) || !gl_pos(base, c.obj, pc)) continue;
        float dx = pc[0] - pa[0], dy = pc[1] - pa[1], dz = pc[2] - pa[2], d2 = dx * dx + dy * dy; if (dz > 1.5f || dz < -1.5f) continue; if (d2 < bd) { bd = d2; best = (int)i; } }
    if (best < 0) return false;
    return kit_pick(ctx, base, actor, best);
}
static void ck_tick(X86Context& ctx, uint8_t* base, uint32_t e) {
    ck_seen(base, e);
    kit_tick(ctx, base, e);
    if (g_ckHold[0] || g_ckHold[1] || g_ckHold[2] || g_ckHold[3]) ck_loose(ctx, base);
    if (!g_ck.phase || e != g_ck.att) return;
    uint32_t now = X86_MEM32(CLOCK), dt = now - g_ck.t0;
    if (now < g_ck.t0 || dt > 60000u || !gptr(g_ck.att)) { ck_unswap(base); g_ck.phase = 0; return; }      // a new match
    float tf = (float)dt * 0.03f * g_ckSpeed; uint32_t f = (uint32_t)tf;      // v135: twice as fast (60 table frames a second), blended between frames
    if (dt / 500u >= g_ck.logn && g_ck.logn < 10u) { g_ck.logn = dt / 500u + 1u; logs("chair kick: at "); logn(dt); logs(" ms attacker motion "); logn(ck_motion(base, g_ck.att)); logs(" at"); gl_logf(X86_MEMF32(g_ck.att + 0xC0u)); logs(","); gl_logf(X86_MEMF32(g_ck.att + 0xC4u)); logs(", victim motion "); logn(gptr(g_ck.vic) ? ck_motion(base, g_ck.vic) : 0u); if (gptr(g_ck.vic)) { logs(" at"); gl_logf(X86_MEMF32(g_ck.vic + 0xC0u)); logs(","); gl_logf(X86_MEMF32(g_ck.vic + 0xC4u)); } logs("\r\n"); flush_log(); }
    if (f + 1u < g_ckN) { g_ck.last = f; ck_chair_at(ctx, base, tf); }
    else if (!g_ck.freed) { ck_chair_at(ctx, base, (float)(g_ckN - 1u)); ck_free_chair(ctx, base); logs("chair kick: the chair is let go\r\n"); flush_log(); }
    if (!g_ck.hit && f >= g_ckKick) {
        g_ck.hit = 1; uint32_t v = g_ck.vic;
        if (gptr(v) && X86_MEMF32(v + 0x330u) > 1.f) {
            uint32_t a = g_ck.att; float hp = X86_MEMF32(v + 0x32Cu), power = 0.f;
            uint32_t t = X86_MEM32(a + 0x184u), arr = gptr(t) ? X86_MEM32(t + 0x24u) : 0, var = X86_MEM32(a + 0x188u), at = gptr(arr) ? X86_MEM32(arr + (24u * 9u + var) * 4u + 8u) : 0;
            if (gptr(at)) power = X86_MEMF32(at);      // the attacker's powered-strike damage (tuning field 24)
            bool own = power >= 0.5f && power <= 5000.f; float dmg = (own ? power : X86_MEMF32(v + 0x330u) * CK_DMG) * g_ckDmgMul, done = 0.f;
            uint32_t pt = g_ckmem + 0x20u, dir = g_ckmem + 0x10u, db; __builtin_memcpy(&db, &dmg, 4);
            X86_MEMF32(pt) = X86_MEMF32(v + 0xC0u); X86_MEMF32(pt + 4u) = X86_MEMF32(v + 0xC4u); X86_MEMF32(pt + 8u) = X86_MEMF32(v + 0xC8u) + 1.2f;
            X86_MEMF32(dir) = g_ck.fy[0]; X86_MEMF32(dir + 4u) = g_ck.fy[1]; X86_MEMF32(dir + 8u) = 0.f;
            uint32_t d13[13] = { a, 1u, 2u, db, pt, dir, 2u, 1u, 0u, 0u, 0u, 0xFFu, 0xFFu };      // a hit of the powered-strike kind, not blockable (he is held in the move)
            gcall(ctx, base, sub_00030510, 0, v, d13, 13, &done);
            float nh = X86_MEMF32(v + 0x32Cu);
            if (!(done > 0.f) && !(nh < hp) && hp > 1.f) { nh = hp - dmg; if (nh < 1.f) nh = 1.f; X86_MEMF32(v + 0x32Cu) = nh; logs("chair kick: (the game's damage call changed nothing - taken off directly)\r\n"); }
            logs("chair kick: THE KICK - attacker's powered strike "); gl_logf(power); logs(own ? "" : " (not usable: 18 % of full health instead)"); logs(" x "); gl_logf(g_ckDmgMul); logs(", the game dealt "); gl_logf(done); logs(", victim health "); gl_logf(hp); logs(" -> "); gl_logf(nh); logs(" of "); gl_logf(X86_MEMF32(v + 0x330u)); logs("\r\n"); flush_log(); }
    }
    if (dt > (uint32_t)((float)g_ckN * 1000.f / (30.f * g_ckSpeed)) + 250u) { ck_unswap(base); ck_free_chair(ctx, base); g_ck.phase = 0; logs("chair kick: done\r\n"); flush_log(); }
}
static void glove_research(X86Context& ctx, uint8_t* base, uint32_t input) {
    uint32_t owner = X86_MEM32(input + 0x5C4u), actor = gptr(owner) ? X86_MEM32(owner + 0xF4u) : 0;
    if (!gptr(actor)) return;
    if (g_gl_button == -2) {
        g_gl_button = -1; sf_cfg();
        logs("steel fists v115: a brute carrying something + LEFT BUMPER = UD's car rip, then the car gloves (x"); gl_logf(g_sfc.dmg); logs(" damage, "); logn(g_sfc.hits); logs(" hits)\r\n"); flush_log();
    }
    if (!g_gmem) g_gmem = guest_malloc(ctx, base, 0x100u);
    sf_tick(ctx, base, actor);
    int k = -1;
    for (int i = 0; i < 4; i++) if (g_gl_in[i] == input) k = i;
    if (k < 0) { k = (int)(g_gl_next++ & 3u); g_gl_in[k] = input; g_gl_held[k] = 0xFFFFFFFFu; g_gl_carry[k] = 0; }
    uint32_t carry = X86_MEM32(owner + 0xF8u), btype = X86_MEM32(actor + 0x210u);
    // the left bumper (XInput, once per game frame)
    if (X86_MEM32(CLOCK) != g_xclock) {
        g_xclock = X86_MEM32(CLOCK);
        uint16_t xb = gl_xpad(), xp = (uint16_t)(xb & ~g_xprev); g_xprev = xb;
        if ((xp & 0x0100u) && btype != 2u) {      // v135: the chair kit (pick up / throw and kick / put down)
            if (!kit_lb(ctx, base, actor) && g_xlogs < 20u) { g_xlogs++; logs("chair kit: left bumper, but no chair in the hand or within 2 m ("); logn(g_kcn); logs(" chair(s) on this stage)\r\n"); flush_log(); }
        }
        if ((xp & 0x0100u) && btype == 2u) {
            bool held = false; uint32_t lo = 0;
            if (g_gl_last[k]) { uint32_t a2[1] = { g_gl_last[k] }; lo = gcall(ctx, base, __imp__sub_000AB770, 0, 0, a2, 1); float po[3], pa[3];
                if (gptr(lo) && gl_pos(base, lo, po) && gl_pos(base, actor, pa)) { float dx = po[0] - pa[0], dy = po[1] - pa[1], dz = po[2] - pa[2]; float dd = __builtin_sqrtf(dx * dx + dy * dy + dz * dz); held = dd < 4.f && !carry; if (dd > 6.f) g_gl_last[k] = 0; } }
            int worn = -1; for (int q = 0; q < 2; q++) if (g_fist[q].phase == 2 && g_fist[q].actor == actor) worn = q;
            if (held) { sf_start(ctx, base, owner, actor, lo); g_gl_last[k] = 0; }
            else if (worn >= 0) sf_fall(ctx, base, g_fist[worn], "left bumper");
            else if (!kit_lb(ctx, base, actor) && g_xlogs < 20u) { g_xlogs++; logs("steel fists: left bumper, but nothing carried\r\n"); flush_log(); }
        }
    }
    if (carry != g_gl_carry[k]) {
        if (carry) {
            uint32_t a[1] = { carry }; uint32_t obj = gcall(ctx, base, __imp__sub_000AB770, 0, 0, a, 1);
            g_gl_last[k] = carry; g_gl_lastobj[k] = obj; g_gl_lastt[k] = X86_MEM32(CLOCK);
            if (g_gl_logs < 30u) { g_gl_logs++; logs("carry: "); logstr(base, actor + 212u); logs(" (body type "); logn(btype); logs(") picked up object "); logx(obj); if (gptr(obj)) { gl_names(base, obj, 0x400u); } logs("\r\n"); flush_log(); }
        }
        g_gl_carry[k] = carry;
    }
}
X86_FUNC(sub_000DB6E0) { g_gb = base;
    uint32_t input = ctx.ecx, owner = X86_MEM32(input + 0x5C4u);
    own(ctx, base, owner ? X86_MEM32(owner + 0xF4u) : 0, __imp__sub_000DB6E0);
    if (g_zn) { z_update(ctx, base, input); imp_frame(ctx, base, input); }
    glove_research(ctx, base, input);
}
static void pym_tick(X86Context& ctx, uint8_t* base, uint32_t actor);
// ---- v119: LIGHT PROBE (Alex: Doc Ock black on the Wrestling Arena after the level lights changed) ----
// Which of the two lighting paths each object really takes, and what light it ends up with. sub_00027CD0(obj) = the light-map
// path, sub_00028590(obj, maxlights) = the level-lights path (both cdecl). After each, the object's light list is read from its
// model instance ([obj+460]: count +400, entries of 32 bytes at +272: direction xyz, radius, colour rgb, weight). Each object is
// logged at its 1st and 200th call; up to 90 objects a load. Lines start "light probe:".
X86_EXTERN_FUNC(__imp__sub_00027CD0);
X86_EXTERN_FUNC(__imp__sub_00028590);
static uint32_t g_lpo[256], g_lpc[256], g_lpn = 0, g_lplog = 0, g_lpclock = 0;
static void lp_f(float f) { if (!(f == f) || f > 1e7f || f < -1e7f) { logs("?"); return; } gl_logf(f); }
static int g_lp_on = -1;
static void light_probe(X86Context& ctx, uint8_t* base, uint32_t obj, int pathA) {
    if (g_lp_on < 0) { char p[700]; path(p, "mods\\turlin_light_probe.txt"); g_lp_on = GetFileAttributesA(p) != 0xFFFFFFFFu; }      // v180: only when asked for
    if (!g_lp_on || !gptr(obj)) return;
    uint32_t now = X86_MEM32(CLOCK);
    if (now + 2000u < g_lpclock) { g_lpn = 0; g_lplog = 0; logs("light probe: new load\r\n"); }
    g_lpclock = now;
    int k = -1; for (uint32_t i = 0; i < g_lpn && i < 256u; i++) if (g_lpo[i] == obj) k = (int)i;
    if (k < 0) { if (g_lpn >= 256u) return; k = (int)g_lpn++; g_lpo[k] = obj; g_lpc[k] = 0; }
    uint32_t c = ++g_lpc[k]; if ((c != 1u && c != 200u) || g_lplog >= 180u) return;
    g_lplog++;
    uint32_t kind = X86_MEM8(obj + 16u), model = X86_MEM32(obj + 460u), sector = X86_MEM32(obj + 36u);
    logs(pathA ? "light probe: MAP   " : "light probe: LEVEL "); logs(c == 1u ? "first " : "later ");
    if (kind == 7u) logstr(base, obj + 212u); else { char nm[48]; nm[0] = 0; uint32_t md = sh_model(base, obj); if (gptr(md)) sh_name(base, md, nm); logs(nm); }
    logs(" kind "); logn(kind); logs(" f60 "); logx(X86_MEM32(obj + 60u)); logs(" f64 "); logx(X86_MEM32(obj + 64u));
    logs(" at "); lp_f(X86_MEMF32(obj + 192u)); logs(","); lp_f(X86_MEMF32(obj + 196u)); logs(","); lp_f(X86_MEMF32(obj + 200u));
    if (gptr(sector)) { logs(" sector lights "); logn(X86_MEM16(sector + 16u)); logs(X86_MEM32(sector + 280u) ? " tree" : " no tree"); } else logs(" NO SECTOR");
    if (gptr(model)) {
        uint32_t n = X86_MEM32(model + 400u); logs(" mflags "); logx(X86_MEM32(model + 4u)); logs(" lights "); logn(n);
        for (uint32_t i = 0; i < n && i < 4u; i++) { uint32_t e = model + 272u + 32u * i;
            logs(" ["); lp_f(X86_MEMF32(e)); logs(","); lp_f(X86_MEMF32(e + 4u)); logs(","); lp_f(X86_MEMF32(e + 8u)); logs(" r "); lp_f(X86_MEMF32(e + 12u));
            logs(" col "); lp_f(X86_MEMF32(e + 16u)); logs(","); lp_f(X86_MEMF32(e + 20u)); logs(","); lp_f(X86_MEMF32(e + 24u)); logs(" w "); lp_f(X86_MEMF32(e + 28u)); logs("]"); }
    } else logs(" no model");
    if (pathA) { uint32_t w = 0x47EF30u; logs(" set amb "); logn(X86_MEM8(w + 6u)); logs(","); logn(X86_MEM8(w + 5u)); logs(","); logn(X86_MEM8(w + 4u));
        for (uint32_t i = 0; i < 4u; i++) { logs(" L"); logn(i); logs(" "); lp_f(X86_MEMF32(w + 32u + 32u * i)); logs(","); lp_f(X86_MEMF32(w + 36u + 32u * i)); logs(","); lp_f(X86_MEMF32(w + 40u + 32u * i)); }
        logs(" tri "); logx(X86_MEM32(obj + 332u)); logs(" box "); logx(X86_MEM32(obj + 316u)); logs(" t312 "); logx(X86_MEM32(obj + 312u)); }
    logs("\r\n"); flush_log();
}
// ---- v121: A CHARACTER'S OWN LIGHT (Alex, Doc Ock on the Daily Bugle: "Dock Ock just looks generally dark everywhere") ----
// A fighter's light = the stage's set + the stage's per-character override (.nlo, by the name of the SLOT the character was
// built on: Doc Ock = The Thing's alt costume, tuned by the artists for that costume, e.g. ambient 2,2,7 and a dim blue light
// on the Bugle). mods\turlin_char_light.txt, one line a character: "<object name> <gain> <ambient add>" (e.g. plr_ock 1.30 28):
// such a character takes NO stage override (obj+996 = -1 = unknown character), and its light = the stage's set with the three
// lights a fighter uses (0, 2, 3) x gain and ambient x gain + add. Applied between the blend (sub_000255E0) and the hand-over
// (sub_000231C0(set in ecx; obj)), on the working set, every frame. Lines "char light:" in the log.
X86_EXTERN_FUNC(__imp__sub_000231C0);
struct ChLt { char nm[32]; float gain, add; };
static ChLt g_cl[24]; static uint32_t g_cln = 0; static int g_cl_read = 0, g_cl_log = 0;
static void cl_cfg() {
    if (g_cl_read) return; g_cl_read = 1;
    char p[700]; path(p, "mods\\turlin_char_light.txt");
    static uint8_t b[2048]; uint32_t n = read_file(p, b, sizeof(b) - 1); if (n == ~0u) return; b[n] = 0;
    for (uint32_t i = 0; i < n && g_cln < 24u; ) {
        uint32_t e = i; while (e < n && b[e] != '\n') e++;
        uint32_t q = i; while (q < e && (b[q] == ' ' || b[q] == '\t')) q++;
        if (q < e && b[q] != '#' && b[q] != '\r') {
            ChLt& c = g_cl[g_cln]; uint32_t k = 0; for (; q < e && b[q] > ' ' && k < 31u; q++) { uint8_t ch = b[q]; if (ch >= 'A' && ch <= 'Z') ch += 32; c.nm[k++] = (char)ch; } c.nm[k] = 0;
            float v[2] = { 1.f, 0.f };
            for (int f = 0; f < 2; f++) {
                while (q < e && (b[q] == ' ' || b[q] == '\t')) q++;
                float x = 0.f, d = 0.f; int any = 0, neg = 0; if (q < e && b[q] == '-') { neg = 1; q++; }
                for (; q < e; q++) { if (b[q] >= '0' && b[q] <= '9') { any = 1; if (d > 0.f) { x += (float)(b[q] - '0') * d; d *= 0.1f; } else x = x * 10.f + (float)(b[q] - '0'); } else if (b[q] == '.' && d == 0.f) d = 0.1f; else break; }
                if (any) v[f] = neg ? -x : x;
            }
            if (k && v[0] >= 0.1f && v[0] <= 4.f && v[1] >= -128.f && v[1] <= 128.f) { c.gain = v[0]; c.add = v[1]; g_cln++; logs("char light: "); logs(c.nm); logs(" gain "); gl_logf(c.gain); logs(" ambient + "); gl_logf(c.add); logs("\r\n"); }
        }
        i = e + 1;
    }
    flush_log();
}
static int cl_find(uint8_t* base, uint32_t obj) {
    if (!g_cln || !gptr(obj)) return -1;
    uint8_t kind = X86_MEM8(obj + 16u); if (kind != 0 && kind != 7) return -1;
    for (uint32_t i = 0; i < g_cln; i++) {
        const char* w = g_cl[i].nm; uint32_t k = 0;
        for (; k < 31u; k++) { uint8_t ch = X86_MEM8(obj + 212u + k); if (ch >= 'A' && ch <= 'Z') ch += 32; if (ch != (uint8_t)w[k]) break; if (!ch) return (int)i; }
    }
    return -1;
}
// ---- v184: CANDLELIGHT ON FIGHTERS AND OBJECTS (Alex: the flames should cast a flickering light on the characters) ----
// The game's 'light' effects only light the level's surfaces, and steadily. Fighters take their light from the light-map set handed
// over in sub_000231C0 (ambient bytes b,g,r at +4, four lights' colours as floats at +32 + 32 i), every other object from the level
// lights (sub_00028590 -> its model's list: count +400, 32-byte entries at +272, colour at +16). Near a candle marker
// (turlight_candle_, the Church's candelabras) both get a warm glow that flickers like fire: each candle has its own rhythm, the
// glow falls off over 8 m.
static float cdl_sin(float x) {
    const float PI = 3.14159265f, TP = 6.28318531f; float q = x / TP; int k = (int)q; if (q < 0.f) k--; x -= (float)k * TP; if (x > PI) x -= TP;
    float y = 1.27323954f * x - 0.40528473f * x * (x < 0.f ? -x : x); return 0.225f * (y * (y < 0.f ? -y : y) - y) + y;
}
static int g_cdl_log = 0; static float g_cdl_max = 0.f;
static float candle_glow(uint8_t* base, uint32_t obj) {      // 0 = none .. about 1.3 = right beside burning candles (already flickering)
    if (!g_tln || !gptr(obj)) return 0.f;
    float x = X86_MEMF32(obj + 192u), y = X86_MEMF32(obj + 196u), z = X86_MEMF32(obj + 200u);
    if (!(x == x && y == y && z == z)) return 0.f;
    float t = (float)X86_MEM32(0x49E924u) * 0.001f, sum = 0.f, sk = 0.f; (void)t;
    for (uint32_t i = 0; i < g_tln && i < 96u; i++) {
        uint32_t c = g_tl[i]; if (!c || !gptr(c)) continue;
        const char* w = g_tlw[i]; if (!(w[9] == 'c' && w[10] == 'a' && w[11] == 'n' && w[12] == 'd')) continue;      // turLight_candle
        uint32_t fl = X86_MEM32(c + 0x3Cu); if (fl == 0xDDDDDDDDu || (fl & 0x1000000u)) continue;                     // freed / going
        float dx = X86_MEMF32(c + 192u) - x, dy = X86_MEMF32(c + 196u) - y, dz = X86_MEMF32(c + 200u) - (z + 1.f);
        float d2 = dx * dx + dy * dy + dz * dz; if (!(d2 < 64.f)) continue;
        float k = 1.f - d2 / 64.f; k *= k;
        // v188: the candle's rhythm = the fire light style of its floor pool (groups 10-15, see sub_00209750 below): candles NN 1-7 style 10,
        // 8-14 style 11, 15-21 style 12 ... (turlight_candle_NN), so floor, wall and fighter flicker together
        uint32_t nn = 0; for (uint32_t q = 0; q < 31u; q++) { uint8_t ch = X86_MEM8(c + 212u + q); if (!ch) break; if (ch >= '0' && ch <= '9') nn = nn * 10u + (uint32_t)(ch - '0'); else nn = 0; }
        uint32_t st = nn ? (nn - 1u) / 7u : 0u; if (st > 5u) st = 5u;
        float f = X86_MEMF32(0x528758u + 20u * (10u + st) + 8u); if (!(f >= 0.f && f <= 1.f)) f = 0.6f;
        sum += k * f; sk += k;
    }
    if (!(sk > 0.f)) return 0.f;
    return (sk > 1.3f ? 1.3f : sk) * (sum / sk);
}
X86_FUNC(sub_000231C0) {
    g_gb = base; uint32_t set = ctx.ecx, obj = X86_MEM32(ctx.esp + 4u);
    cl_cfg(); int k = cl_find(base, obj);
    if (k >= 0 && gptr(set)) {
        float g = g_cl[k].gain, ad = g_cl[k].add;
        for (uint32_t j = 0; j < 3u; j++) { float v = (float)X86_MEM8(set + 4u + j) * g + ad; X86_MEM8(set + 4u + j) = (uint8_t)(v < 0.f ? 0.f : v > 255.f ? 255.f : v); }
        static const uint32_t LI[3] = { 0u, 2u, 3u };
        for (uint32_t i = 0; i < 3u; i++) for (uint32_t j = 0; j < 3u; j++) { uint32_t a = set + 32u + 32u * LI[i] + 4u * j; float v = X86_MEMF32(a); if (v == v && v >= 0.f && v < 2000.f) { v *= g; X86_MEMF32(a) = v > 255.f ? 255.f : v; } }
        if (g_cl_log < 6) { g_cl_log++; logs("char light: applied to "); logs(g_cl[k].nm); logs("\r\n"); flush_log(); }
    }
    if (gptr(set)) {      // v184: candlelight on a fighter: warm ambient + his main light warmer and brighter, flickering
        float g = candle_glow(base, obj);
        if (g > 0.01f) {
            static const float AMB[3] = { 10.f, 34.f, 66.f };      // v188: stronger (was 6, 20, 38)
            static const float AMB_OLD[3] = { 6.f, 20.f, 38.f }; (void)AMB_OLD;      // b, g, r added at full glow
            for (uint32_t j = 0; j < 3u; j++) { float v = (float)X86_MEM8(set + 4u + j) + AMB[j] * g; X86_MEM8(set + 4u + j) = (uint8_t)(v > 255.f ? 255.f : v); }
            static const float KEY[3] = { 84.f, 52.f, 16.f };      // v188: stronger (was 44, 27, 9)      // r, g, b added to light 0
            for (uint32_t j = 0; j < 3u; j++) { uint32_t a = set + 32u + 4u * j; float v = X86_MEMF32(a); if (v == v && v >= 0.f && v < 2000.f) { v += KEY[j] * g; X86_MEMF32(a) = v > 255.f ? 255.f : v; } }
            if (g_cdl_log < 4 || (g > g_cdl_max + 0.25f && g_cdl_log < 16)) { g_cdl_log++; if (g > g_cdl_max) g_cdl_max = g; logs("candlelight: on a fighter, glow "); gl_logf(g); logs(" ambient now "); logn(X86_MEM8(set + 6u)); logs(","); logn(X86_MEM8(set + 5u)); logs(","); logn(X86_MEM8(set + 4u)); logs(" light 0 "); gl_logf(X86_MEMF32(set + 32u)); logs("\r\n"); flush_log(); }
        }
    }
    __imp__sub_000231C0(ctx, base);
}
X86_FUNC(sub_00027CD0) { g_gb = base; uint32_t obj = X86_MEM32(ctx.esp + 4u);
    cl_cfg(); if (cl_find(base, obj) >= 0) X86_MEM32(obj + 996u) = 0xFFFFFFFFu;      // v121: no stage override for a character with its own light
    __imp__sub_00027CD0(ctx, base); light_probe(ctx, base, obj, 1); }
struct CdlObj { uint32_t obj; float base0[3], wrote[3]; };
static CdlObj g_cdo[128];
static int g_cdl_olog = 0;
X86_FUNC(sub_00028590) { g_gb = base; uint32_t obj = X86_MEM32(ctx.esp + 4u); __imp__sub_00028590(ctx, base); light_probe(ctx, base, obj, 0);
    if (g_tln && gptr(obj)) {      // v184: candlelight on an object near the candles: its lights warmer and brighter, flickering
        float g = candle_glow(base, obj); uint32_t model = X86_MEM32(obj + 460u);
        if (g > 0.01f && gptr(model)) {
            uint32_t n = X86_MEM32(model + 400u); static const float ADD[3] = { 60.f, 38.f, 12.f };
            // the game may keep an object's list from frame to frame: remember what was written, so the glow is always put on
            // the game's own values (never on top of last frame's glow)
            uint32_t h = (obj >> 4) & 127u; CdlObj& M = g_cdo[h];
            if (n >= 1u && n <= 4u) {
                uint32_t e0 = model + 272u + 16u; float cur[3] = { X86_MEMF32(e0), X86_MEMF32(e0 + 4u), X86_MEMF32(e0 + 8u) };
                bool same = M.obj == obj && cur[0] == M.wrote[0] && cur[1] == M.wrote[1] && cur[2] == M.wrote[2];
                if (!same) { M.obj = obj; for (int j = 0; j < 3; j++) M.base0[j] = cur[j]; }
                for (uint32_t j = 0; j < 3u; j++) { float v = M.base0[j]; if (v == v && v >= 0.f && v < 2000.f) { v = v * (1.f + 0.35f * g) + ADD[j] * g; if (v > 255.f) v = 255.f; X86_MEMF32(e0 + 4u * j) = v; M.wrote[j] = v; } else M.wrote[j] = cur[j]; }
            }
            if (g_cdl_olog < 3) { g_cdl_olog++; logs("candlelight: on an object, glow "); gl_logf(g); logs(" lights "); logn(n); logs("\r\n"); flush_log(); }
        }
    } }
// ---- v122: THE CAGE COLLAPSES (Alex, Wrestling Arena: "If the cage takes 10 hits, I want it to collapse. You can make it 5
// pieces, 1 for each wall. Shatter the roof on impact with the ground, and it should damage the players") ----
// The stage's cage is five objects (xarena/sm1cage.py): models turcage_s / _n / _e / _w (a wall each, origin = the middle of its
// bottom outer edge) and turcage_roof (origin = the ring's middle at the roof's underside), parent brk_gcrailing, health 1,000,000
// so the game itself never breaks them. A breakable's health = float obj+680 (max +684; sub_000A6B40 acts on it).
//  - every drop of a wall's health = one HIT (at most one per 150 ms);
//  - at CG_HITS hits all five are held (keyframed, off the fighters' collision layer, as the steel-fists gloves) and placed every
//    frame: each wall turns outward about its bottom edge (0.12 s apart, 98 degrees = its top on the arena floor), the roof waits
//    0.45 s and falls straight down;
//  - when the roof reaches the mat it is broken the game's way (sub_000A65E0: its 16 cells become pieces), the pieces are thrown
//    outward and up, effect cageBoom, and every fighter inside the cage's footprint loses CG_DMG of its full health (not below 1).
// Log lines "cage:". A rematch loads the stage again = a fresh cage.
#define CG_HITS 10u
#define CG_DMG 0.15f
static uint32_t g_cgo[5], g_cgreg = 0, g_cghits = 0, g_cgphase = 0, g_cgt0 = 0, g_cgclock = 0, g_cghitT = 0, g_cgA[4], g_cgmem = 0, g_cgland = 0;
static float g_cghp[4], g_cgM[5][16]; static uint8_t g_cghave[4]; static int g_cglog = 0;
static float g_cgC[3], g_cgH[4]; static uint8_t g_cgChave = 0;      // v129: the ring's middle + mat height; the fighters' health last frame
// ---- v124: THE RING ROPES HOLD AND GIVE (Alex: "Can we give the ropes collision? Can they be a little stretchy like a wrestling
// ring?") ----
// Once the cage is down the ring's ropes are a SOFT wall, made here (a static collision wall cannot give): the rope line is a
// square RP_R from the ring's middle. A fighter whose feet are at mat height (RP_Z0..RP_Z1 over the mat: he can still jump over,
// or be thrown over) and who is d past the line gets, on the Havok step (sub_002CEC40, where Bullet Time already rewrites
// fighters' velocities: body [actor+0x198], motion [body+0x50], velocity +0xD0), his speed into the ropes cut by d / RP_D and a
// push back of RP_B x d m/s: walking into them he sinks ~0.4 m and stops, let go and they return him; thrown in, he is slowed,
// then flung back. It works from outside too (a fighter standing on the apron). Which side a fighter is on is remembered.
// The ropes of each side are an object (turrope_s/n/e/w): it is held and shifted with the deepest fighter (0.6 x d, eased).
#define RP_R 6.75f
#define RP_D 1.30f      // v126 (Alex: "Can they stretch a little more? It looks good, but the effect is barely there"): was 0.70
#define RP_B 4.0f       // v126: was 6.0 (softer: a walker sinks ~0.65 m, a thrown fighter ~1 m)
#define RP_Z0 -1.0f      // v127: was -0.25. The ring platform ends 0.45 m past the rope line: a fighter 1 m into the ropes has stepped off it (0.83 m down) and was let go
#define RP_Z1 1.0f
// v125 (Alex: "Can we just make it bend and stretch like a rope?"): each side's ropes are RP_N lengths, objects turrope_<side><n>
// (n = 0.. along +x for s / n, +y for e / w; origin = the middle of the length on the rope line). The side is a line of RP_N + 1
// points: the two at the posts never move, the others are pulled towards a TENT - straight from each post to the fighter's place
// along the rope, as deep as he is in it - by a spring (so the rope swings back and settles when he lets go). Each length is put
// between its two points: turned, shifted, and stretched along itself (the stretch only in the drawn matrix; its body gets the
// plain turn).
#define RP_N 8
#define RP_L 7.0f
static uint32_t g_rpo[4][RP_N]; static float g_rpM[4][RP_N][16], g_rpd[4], g_rpa[4], g_rpw[4][RP_N + 1], g_rpu[4][RP_N + 1], g_rpc[3]; static uint8_t g_rpheld[4][RP_N], g_rpmov[4], g_rpin[4], g_rpon = 0; static int g_rplog = 0;
static void rp_reset() {
    for (int i = 0; i < 4; i++) { g_rpin[i] = 1; g_rpd[i] = 0.f; g_rpa[i] = 0.f; g_rpmov[i] = 0;
        for (int j = 0; j < RP_N; j++) { g_rpo[i][j] = 0; g_rpheld[i][j] = 0; }
        for (int j = 0; j <= RP_N; j++) { g_rpw[i][j] = 0.f; g_rpu[i][j] = 0.f; } }
    g_rpon = 0; g_rplog = 0;
}
static void rp_register(uint8_t* base, uint32_t obj, const char* nm) {
    for (uint32_t i = 0; nm[i]; i++) {
        const char* w = "turrope_"; uint32_t j = 0; while (w[j] && nm[i + j] == w[j]) j++;
        if (w[j]) continue;
        char c = nm[i + j], n = nm[i + j + 1]; int k = c == 's' ? 0 : c == 'n' ? 1 : c == 'e' ? 2 : c == 'w' ? 3 : -1;
        if (k < 0 || n < '0' || n >= '0' + RP_N) return;
        g_rpo[k][n - '0'] = obj; return;
    }
}
static void rp_step(uint8_t* base) {      // before each Havok step
    if (!g_rpon) return;
    for (int i = 0; i < 4; i++) {
        uint32_t a = g_cgA[i]; if (!gptr(a) || !(X86_MEMF32(a + 0x330u) > 1.f)) continue;
        uint32_t rb = X86_MEM32(a + 0x198u), m = gptr(rb) ? X86_MEM32(rb + 0x50u) : 0; if (!gptr(m)) continue;
        float p[2] = { X86_MEMF32(a + 192u) - g_rpc[0], X86_MEMF32(a + 196u) - g_rpc[1] }, z = X86_MEMF32(a + 200u) - g_rpc[2];
        if (!(sh_ok(p[0]) && sh_ok(p[1]) && sh_ok(z))) continue;
        float ax = p[0] < 0.f ? -p[0] : p[0], ay = p[1] < 0.f ? -p[1] : p[1], mx = ax > ay ? ax : ay;
        bool feet = z > RP_Z0 && z < RP_Z1;
        // v128 (Alex: "You can walk through the ropes from the outside"): a fighter 5 cm inside the line counted as inside at once,
        // so the ropes never met one coming in. The side now changes only CLEAR of the ropes' reach, or over the top.
        bool over = z >= RP_Z1;
        if (mx < RP_R - RP_D - 0.15f || (over && mx < RP_R - 0.05f)) g_rpin[i] = 1;                 // clearly inside, or came in over the top
        else if (mx > RP_R + RP_D + 0.15f || (over && mx > RP_R + 0.05f)) g_rpin[i] = 0;            // clearly outside, or went out over the top
        else if (g_rpin[i] && z < -0.5f && mx > 7.25f) g_rpin[i] = 0;                               // down on the arena floor beside the ring
        if (!feet) continue;
        int e = ax > ay ? 0 : 1; float s = p[e] < 0.f ? -1.f : 1.f, d, dir;      // dir: +1 = the push is towards the ring's middle
        if (g_rpin[i]) { d = mx - RP_R; dir = 1.f; } else { d = RP_R - mx; dir = -1.f; if ((e == 0 ? ay : ax) > RP_R + 0.3f) continue; }
        if (d <= 0.f) continue; if (d > RP_D) d = RP_D;
        float v = X86_MEMF32(m + 0xD0u + 4u * (uint32_t)e); if (!sh_ok(v)) continue;
        float into = v * s * dir;      // > 0 = moving into the ropes
        float out = into > 0.f ? into * (1.f - d / RP_D) - RP_B * d : into - 0.5f * RP_B * d;
        X86_MEMF32(m + 0xD0u + 4u * (uint32_t)e) = out * s * dir;
        int side = e == 0 ? (s > 0.f ? 2 : 3) : (s > 0.f ? 1 : 0); float sd = d * dir;
        if ((sd < 0.f ? -sd : sd) > (g_rpd[side] < 0.f ? -g_rpd[side] : g_rpd[side])) { g_rpd[side] = sd; g_rpa[side] = p[1 - e]; }
        if (g_rplog < 12 && d > 0.2f) { g_rplog++; logs("ropes: fighter "); logn((uint32_t)i); logs(dir > 0.f ? " in the ropes from inside, " : " in the ropes from outside, "); gl_logf(d); logs(" m deep, speed "); gl_logf(into); logs(" -> "); gl_logf(out); logs("\r\n"); flush_log(); }
    }
}
static void rp_show(X86Context& ctx, uint8_t* base) {      // once a frame: the rope lengths follow
    static const float D[4][2] = { { 0.f, -1.f }, { 0.f, 1.f }, { 1.f, 0.f }, { -1.f, 0.f } };      // outward
    static const float A[4][2] = { { 1.f, 0.f }, { 1.f, 0.f }, { 0.f, 1.f }, { 0.f, 1.f } };        // along (the way n counts)
    if (!g_rpon || !g_cgmem) return;
    const float h = 2.f * RP_L / (float)RP_N;
    for (int k = 0; k < 4; k++) {
        float d = g_rpd[k] * 1.2f, a = g_rpa[k]; g_rpd[k] = 0.f;      // v126: drawn 1.2 x as deep
        if (a > RP_L - 0.9f) a = RP_L - 0.9f; if (a < -RP_L + 0.9f) a = -RP_L + 0.9f;
        bool mov = false;
        for (int j = 1; j < RP_N; j++) {
            float t = -RP_L + h * (float)j, tg = d == 0.f ? 0.f : (t < a ? d * (t + RP_L) / (a + RP_L) : d * (RP_L - t) / (RP_L - a));
            g_rpu[k][j] = g_rpu[k][j] * 0.80f + (tg - g_rpw[k][j]) * 0.22f; g_rpw[k][j] += g_rpu[k][j];      // v126: looser = it swings longer (was 0.70 / 0.30). v127: v126's comment had cut the second statement off = the ropes never moved
            float w = g_rpw[k][j] < 0.f ? -g_rpw[k][j] : g_rpw[k][j], u = g_rpu[k][j] < 0.f ? -g_rpu[k][j] : g_rpu[k][j];
            if (w > 0.003f || u > 0.003f) mov = true; else { g_rpw[k][j] = 0.f; g_rpu[k][j] = 0.f; }
        }
        if (!mov && !g_rpmov[k]) continue;      // at rest and already put straight
        static int rsl = 0; bool lg = mov && !g_rpmov[k] && rsl < 10; uint32_t placed = 0, okn = 0; if (lg) rsl++;      // v127: what the drawing does (Alex on v126: "the ropes don't appear to move anymore")
        g_rpmov[k] = mov ? 1 : 0;
        for (int j = 0; j < RP_N; j++) {
            uint32_t o = g_rpo[k][j]; if (!gptr(o) || !gptr(X86_MEM32(o + 408u))) continue;
            char nm[48]; sh_name(base, sh_model(base, o), nm); if (!sh_has(nm, "turrope_")) { g_rpo[k][j] = 0; continue; }
            if (!g_rpheld[k][j]) { for (uint32_t q = 0; q < 16u; q++) g_rpM[k][j][q] = X86_MEMF32(o + 144u + 4u * q); sf_hold(ctx, base, o); g_rpheld[k][j] = 1; }
            const float* M0 = g_rpM[k][j];
            float dw = g_rpw[k][j + 1] - g_rpw[k][j], mid = 0.5f * (g_rpw[k][j + 1] + g_rpw[k][j]), len = __builtin_sqrtf(h * h + dw * dw);
            float ux = (A[k][0] * h + D[k][0] * dw) / len, uy = (A[k][1] * h + D[k][1] * dw) / len;      // the length's new direction
            float nx = (D[k][0] * h - A[k][0] * dw) / len, ny = (D[k][1] * h - A[k][1] * dw) / len;      // and its outward side
            uint32_t M = g_cgmem + 0x40u; float st = len / h, rows[2][2];
            for (int r = 0; r < 2; r++) {      // rows 0, 1 = where the object's x and y axes go
                float ca = M0[4 * r] * A[k][0] + M0[4 * r + 1] * A[k][1], cd = M0[4 * r] * D[k][0] + M0[4 * r + 1] * D[k][1];
                X86_MEMF32(M + 16u * r) = ca * ux + cd * nx; X86_MEMF32(M + 16u * r + 4u) = ca * uy + cd * ny; X86_MEMF32(M + 16u * r + 8u) = M0[4 * r + 2]; X86_MEMF32(M + 16u * r + 12u) = M0[4 * r + 3];
                rows[r][0] = ca * ux * st + cd * nx; rows[r][1] = ca * uy * st + cd * ny;
            }
            for (uint32_t q = 8u; q < 16u; q++) X86_MEMF32(M + 4u * q) = M0[q];
            X86_MEMF32(M + 48u) = M0[12] + D[k][0] * mid; X86_MEMF32(M + 52u) = M0[13] + D[k][1] * mid;
            sf_place(ctx, base, o, M); placed++; if (g_rpheld[k][j]) okn++;
            if (lg && j == 3) { logs("ropes: side "); logn((uint32_t)k); logs(" starts to move: depth "); gl_logf(d); logs(" at "); gl_logf(a); logs(", length 3 drawn at "); gl_logf(X86_MEMF32(o + 192u)); logs(","); gl_logf(X86_MEMF32(o + 196u)); logs(" (rest "); gl_logf(M0[12]); logs(","); gl_logf(M0[13]); logs("), flags "); logx(X86_MEM32(o + 60u)); logs("\r\n"); flush_log(); }
            for (int r = 0; r < 2; r++) { X86_MEMF32(o + 144u + 16u * r) = rows[r][0]; X86_MEMF32(o + 144u + 16u * r + 4u) = rows[r][1]; }      // the stretch, drawn only
        }
    }
}
static void cg_register(uint8_t* base, uint32_t obj, const char* nm) {
    uint32_t nowc = X86_MEM32(0x49E924u);
    if (!g_cgreg || nowc < g_cgreg || nowc - g_cgreg > 3000u) {      // a new stage load: a fresh cage
        for (int i = 0; i < 5; i++) g_cgo[i] = 0;
        for (int i = 0; i < 4; i++) { g_cghave[i] = 0; g_cgA[i] = 0; }
        g_cghits = 0; g_cgphase = 0; g_cgland = 0; g_cglog = 0; g_cgChave = 0; for (int i = 0; i < 4; i++) g_cgH[i] = 0.f; rp_reset();
    }
    g_cgreg = nowc ? nowc : 1u;
    if (sh_has(nm, "turrope_")) { rp_register(base, obj, nm); static int rl = 0; if (rl++ < 2) { logs("ropes: rope lengths listed ("); logs(nm); logs(" ...)\r\n"); flush_log(); } return; }
    for (uint32_t i = 0; nm[i]; i++) {
        const char* w = "turcage_"; uint32_t j = 0; while (w[j] && nm[i + j] == w[j]) j++;
        if (w[j]) continue;
        char c = nm[i + j]; int k = c == 's' ? 0 : c == 'n' ? 1 : c == 'e' ? 2 : c == 'w' ? 3 : c == 'r' ? 4 : -1;
        if (k < 0 || g_cgo[k] == obj) return;
        g_cgo[k] = obj; logs("cage: object "); logs(nm); logs(" = "); logx(obj); logs("\r\n"); flush_log(); return;
    }
}
static uint32_t cg_obj(uint8_t* base, int k) {
    uint32_t o = g_cgo[k]; if (!gptr(o) || !gptr(X86_MEM32(o + 408u))) return 0;
    char nm[48]; sh_name(base, sh_model(base, o), nm); if (!sh_has(nm, "turcage_")) { g_cgo[k] = 0; return 0; }
    return o;
}
// no C maths library is linked into the engine: sine / cosine by series (phi is 0..1.71 here; good to 1e-5 up to 2)
static float cg_sin(float x) { float x2 = x * x; return x * (1.f - x2 / 6.f * (1.f - x2 / 20.f * (1.f - x2 / 42.f * (1.f - x2 / 72.f * (1.f - x2 / 110.f))))); }
static float cg_cos(float x) { float x2 = x * x; return 1.f - x2 / 2.f * (1.f - x2 / 12.f * (1.f - x2 / 30.f * (1.f - x2 / 56.f * (1.f - x2 / 90.f * (1.f - x2 / 132.f))))); }
static void cg_wall(X86Context& ctx, uint8_t* base, int k, float phi) {      // wall k turned phi outward about its bottom edge
    static const float D[4][2] = { { 0.f, -1.f }, { 0.f, 1.f }, { 1.f, 0.f }, { -1.f, 0.f } };
    uint32_t o = cg_obj(base, k); if (!o) return;
    float u[3] = { -D[k][1], D[k][0], 0.f }, c = cg_cos(phi), s = cg_sin(phi); uint32_t M = g_cgmem;
    for (int r = 0; r < 3; r++) {
        const float* v = &g_cgM[k][4 * r]; float d = u[0] * v[0] + u[1] * v[1] + u[2] * v[2];
        float cr[3] = { u[1] * v[2] - u[2] * v[1], u[2] * v[0] - u[0] * v[2], u[0] * v[1] - u[1] * v[0] };
        for (int j = 0; j < 3; j++) X86_MEMF32(M + 16u * r + 4u * j) = v[j] * c + cr[j] * s + u[j] * d * (1.f - c);
        X86_MEMF32(M + 16u * r + 12u) = g_cgM[k][4 * r + 3];
    }
    for (int j = 0; j < 4; j++) X86_MEMF32(M + 48u + 4u * j) = g_cgM[k][12 + j];
    sf_place(ctx, base, o, M);
}
static void cg_landed(X86Context& ctx, uint8_t* base, uint32_t roof, float cx, float cy, float matz) {
    sf_fx_start(ctx, base, roof, "cageBoom");
    uint32_t n = 0;
    if (X86_MEM32(roof + 672u) & 64u) {
        g_shOn = 1; g_shN = 0;
        for (int q = 0; q < 2 && g_shN == 0; q++) { uint32_t b5[5] = { 12u, 0, 0, 0, 0 }; gcall(ctx, base, sub_000A65E0, 0, roof, b5, 5); }
        g_shOn = 0; n = g_shN;
        for (uint32_t i = 0; i < n; i++) {
            uint32_t pc = g_shP[i]; if (!gptr(pc) || !X86_MEM8(pc + 17u)) continue;
            uint32_t b = X86_MEM32(pc + 408u), m = gptr(b) ? X86_MEM32(b + 80u) : 0; if (!gptr(m)) continue;
            float r[2] = { X86_MEMF32(m + 128u) - cx, X86_MEMF32(m + 132u) - cy };
            if (!(sh_ok(r[0]) && sh_ok(r[1]))) r[0] = r[1] = 0.f;
            float rl = __builtin_sqrtf(r[0] * r[0] + r[1] * r[1]); if (rl < 0.3f) { r[0] = sh_rnd(); r[1] = sh_rnd(); rl = 1.f; }
            float sp = 3.f + 2.f * (sh_rnd() + 1.f);
            X86_MEMF32(m + 208u) = r[0] / rl * sp + sh_rnd(); X86_MEMF32(m + 212u) = r[1] / rl * sp + sh_rnd(); X86_MEMF32(m + 216u) = 3.f + 2.f * (sh_rnd() + 1.f);
            for (int k = 0; k < 3; k++) X86_MEMF32(m + 224u + 4u * k) = 5.f * sh_rnd();
        }
        g_shN = 0;
    }
    uint32_t hurt = 0;
    for (int i = 0; i < 4; i++) {
        uint32_t a = g_cgA[i]; if (!gptr(a)) continue;
        float mx = X86_MEMF32(a + 0x330u), hp = X86_MEMF32(a + 0x32Cu); if (!(mx > 1.f) || !(hp > 1.f)) continue;
        float x = X86_MEMF32(a + 192u) - cx, y = X86_MEMF32(a + 196u) - cy, z = X86_MEMF32(a + 200u) - matz;
        if (!(x > -7.4f && x < 7.4f && y > -7.4f && y < 7.4f && z > -1.5f && z < 5.f)) continue;
        float nh = hp - CG_DMG * mx; X86_MEMF32(a + 0x32Cu) = nh < 1.f ? 1.f : nh; hurt++;
    }
    logs("cage: the roof LANDED and broke into "); logn(n); logs(" pieces; "); logn(hurt); logs(" fighter(s) hurt\r\n"); flush_log();
}
// ---- v129: CLIMBABLE CAGE WALLS (Alex: "Can we make the cage walls climbable by characters who can climb? I want to be able to
// recreate the iconic Bonesaw scene"; a climber got nothing from the wall objects' collision boxes) ----
// The stage (mksm1ring.py cagecoll) now has four LEVEL collision slabs where the walls stand (level collision is what the game's
// wall climbing uses), their inner face 3 cm in front of the objects' boxes. Level collision cannot be switched off, so at the
// COLLAPSE all committed guest memory is searched once for the slabs' 32 corners - their coordinates are a signature (CG_SL_*, the
// same odd numbers as in mksm1ring.py) - and every copy is sunk 1 km: the collision tree still points at the triangles, but they
// are not there any more. A stage load reads them fresh.
// The slab now takes the blows a thrown fighter gave the wall object, so a HIT is also: a fighter loses health within 0.9 m of a
// standing wall (pinned / thrown against the cage). One hit per 150 ms as before.
#define CG_SL_HALF 7.0613f
#define CG_SL_IN 6.7007f
#define CG_SL_OUT 7.1009f
#define CG_SL_Z0 0.0117f
#define CG_SL_Z1 6.6383f
static bool cg_near(float v, float w) { float e = v - w; return e < 0.002f && e > -0.002f; }
static uint32_t cg_sink_slabs(uint8_t* base) {
    uint32_t n = 0; uint64_t a = 0x10000ull; const float cx = g_cgC[0], cy = g_cgC[1], z0 = g_cgC[2] + CG_SL_Z0, z1 = g_cgC[2] + CG_SL_Z1;
    while (a < 0x04000000ull) {
        MemInfo mi;
        if (!VirtualQuery(g_gb + a, &mi, sizeof mi) || !mi.size) break;
        uint64_t lo = (uint64_t)((uint8_t*)mi.base - g_gb), hi = lo + mi.size;
        if (hi > 0x04000000ull) hi = 0x04000000ull;
        if (mi.state == 0x1000u && !(mi.prot & 0x101u) && mi.prot && (mi.prot & 0x44u)) {      // committed, readable + writable
            for (uint32_t p = (uint32_t)((a + 3ull) & ~3ull), e = (uint32_t)hi; p + 12u <= e; p += 4u) {
                float z = X86_MEMF32(p + 8u); if (!(cg_near(z, z0) || cg_near(z, z1))) continue;
                float x = X86_MEMF32(p) - cx, y = X86_MEMF32(p + 4u) - cy; if (x < 0.f) x = -x; if (y < 0.f) y = -y;
                bool hit = (cg_near(x, CG_SL_HALF) && (cg_near(y, CG_SL_IN) || cg_near(y, CG_SL_OUT))) || (cg_near(y, CG_SL_HALF) && (cg_near(x, CG_SL_IN) || cg_near(x, CG_SL_OUT)));
                if (!hit) continue;
                X86_MEMF32(p + 8u) = z - 1000.f; n++; p += 8u;
                if (n >= 512u) return n;
            }
        }
        a = hi > a ? hi : a + 0x1000ull;
    }
    return n;
}
static void cg_tick(X86Context& ctx, uint8_t* base, uint32_t actor) {
    if (!g_cgreg) return;
    if (gptr(actor) && X86_MEMF32(actor + 0x330u) > 1.f) {      // the fighters (max health)
        int have = 0, fr = -1; for (int i = 0; i < 4; i++) { if (g_cgA[i] == actor) have = 1; else if (!g_cgA[i] && fr < 0) fr = i; }
        if (!have && fr >= 0) g_cgA[fr] = actor;
        for (int i = 0; i < 4; i++) if (g_cgA[i] == actor) {      // v129: hurt while pinned against a standing wall = a hit on the cage
            float hp = X86_MEMF32(actor + 0x32Cu), was = g_cgH[i]; g_cgH[i] = hp;
            if (g_cgphase == 0u && g_cgChave && was > 0.f && hp < was - 0.5f) {
                float x = X86_MEMF32(actor + 192u) - g_cgC[0], y = X86_MEMF32(actor + 196u) - g_cgC[1], z = X86_MEMF32(actor + 200u) - g_cgC[2];
                if (x < 0.f) x = -x; if (y < 0.f) y = -y; float mx = x > y ? x : y; uint32_t nw = X86_MEM32(CLOCK);
                if (mx > CG_SL_IN - 0.9f && mx < CG_SL_IN + 0.3f && z > -0.3f && z < 6.6f && (nw < g_cghitT || nw - g_cghitT > 150u)) {
                    g_cghits++; g_cghitT = nw;
                    if (g_cglog < 40) { g_cglog++; logs("cage: hit "); logn(g_cghits); logs(" (a fighter hurt against the cage, -"); gl_logf(was - hp); logs(")\r\n"); flush_log(); }
                }
            }
        }
    }
    uint32_t now = X86_MEM32(CLOCK); if (now == g_cgclock) return; g_cgclock = now;
    rp_show(ctx, base);
    if (g_cgphase >= 3u) return;
    uint32_t o[5]; for (int k = 0; k < 5; k++) { o[k] = cg_obj(base, k); if (!o[k] && (g_cgphase == 0u || k == 4)) return; }
    if (!g_cgmem) { g_cgmem = guest_malloc(ctx, base, 0x80u); if (!g_cgmem) return; }
    if (g_cgphase == 0u) {
        if (!g_cgChave) { g_cgC[0] = X86_MEMF32(o[4] + 192u); g_cgC[1] = X86_MEMF32(o[4] + 196u); g_cgC[2] = X86_MEMF32(o[0] + 200u); g_cgChave = 1; }
        for (int k = 0; k < 4; k++) {
            float h = X86_MEMF32(o[k] + 680u); if (!(h == h)) continue;
            if (!g_cghave[k]) { g_cghave[k] = 1; g_cghp[k] = h; if (k == 0) { logs("cage: ready, wall health "); gl_logf(h); logs(", "); logn(CG_HITS); logs(" hits bring it down\r\n"); flush_log(); } continue; }
            if (h < g_cghp[k] - 0.5f && (now < g_cghitT || now - g_cghitT > 150u)) {
                g_cghits++; g_cghitT = now;
                if (g_cglog < 40) { g_cglog++; logs("cage: hit "); logn(g_cghits); logs(" (wall "); logn((uint32_t)k); logs(", -"); gl_logf(g_cghp[k] - h); logs(")\r\n"); flush_log(); }
            }
            g_cghp[k] = h;
        }
        if (g_cghits < CG_HITS) return;
        for (int k = 0; k < 5; k++) for (uint32_t j = 0; j < 16u; j++) g_cgM[k][j] = X86_MEMF32(o[k] + 144u + 4u * j);
        // v123 (Alex on v122: "there's still a cage there after the collapse ... we should be able to fight throughout the arena"):
        // a held wall kept its collision box where it stood. Each wall is now BROKEN the game's way first: its body becomes the
        // broken state's (a 0.1 m box by the hinge), the same model is drawn, and that is what falls.
        for (int k = 0; k < 4; k++) if (X86_MEM32(o[k] + 672u) & 64u) {
            g_shOn = 1; g_shN = 0; uint32_t b5[5] = { 12u, 0, 0, 0, 0 }; gcall(ctx, base, sub_000A65E0, 0, o[k], b5, 5); g_shOn = 0; g_shN = 0;
            for (uint32_t j = 0; j < 16u; j++) X86_MEMF32(o[k] + 144u + 4u * j) = g_cgM[k][j];
        }
        for (int k = 0; k < 5; k++) { uint32_t q = cg_obj(base, k); if (q) sf_hold(ctx, base, q); else { logs("cage: piece "); logn((uint32_t)k); logs(" has no body after the break\r\n"); } }
        g_cgphase = 1u; g_cgt0 = now; g_cgland = 0;
        g_rpc[0] = g_cgM[4][12]; g_rpc[1] = g_cgM[4][13]; g_rpc[2] = g_cgM[0][14]; g_rpon = 1;      // v124: the ropes are the ring's edge now
        { uint32_t sk = cg_sink_slabs(base); logs("cage: COLLAPSE; "); logn(sk); logs(" corners of the walls' level collision sunk (32 a copy)\r\n"); flush_log(); }
        return;
    }
    float t = (float)(now - g_cgt0) * 0.001f; if (now < g_cgt0) t = 0.f;
    for (int k = 0; k < 4; k++) { float ti = t - 0.12f * (float)k; if (ti <= 0.f) continue; float phi = 0.5f * 2.8f * ti * ti; if (phi > 1.71f) phi = 1.71f; cg_wall(ctx, base, k, phi); }
    if (!g_cgland) {
        float tr = t - 0.45f, drop = tr > 0.f ? 0.5f * 14.f * tr * tr : 0.f, H = g_cgM[4][14] - g_cgM[0][14] - 0.03f; if (H < 0.5f) H = 0.5f;
        bool land = drop >= H; if (land) drop = H;
        uint32_t M = g_cgmem; for (uint32_t j = 0; j < 16u; j++) X86_MEMF32(M + 4u * j) = g_cgM[4][j];
        X86_MEMF32(M + 56u) = g_cgM[4][14] - drop;
        if (tr > 0.f) sf_place(ctx, base, o[4], M);
        if (land) { g_cgland = 1; cg_landed(ctx, base, o[4], g_cgM[4][12], g_cgM[4][13], g_cgM[0][14]); }
    }
    if (g_cgland && t > 0.36f + 1.2f) { g_cgphase = 3u; logs("cage: down\r\n"); flush_log(); }
}
// ---- v117: CPU vs CPU (Alex: "Can we add a cpu vs cpu mode for testing?") ----
// A fighter's brain makes its input in sub_000B9100 (thiscall brain): actor = [brain+244], player record p = [actor+780]; no record
// or bit 4 of [p+52] = an AI input (1504 bytes, ctor 0xBFD80), else a human input (2304 bytes, ctor 0xBFCD0); kept at [brain+452].
// The game's own switch is sub_000B93C0(brain; mode): 0 human, 1 AI (old input shut down and freed, new one made).
// Clicking BOTH STICKS together (XInput 0x40 + 0x80) during a match flips every human fighter between the pad and the CPU, at once
// and for the following matches, until clicked again. mods\turlin_cpu_vs_cpu.txt = start with it on.
X86_EXTERN_FUNC(__imp__sub_000B9100);
struct CpuB { uint32_t brain, actor, gen, old, saved; };
static CpuB g_cpub[8]; static uint32_t g_cpun = 0, g_cpu_gen = 1, g_cpu_clock = 0; static int g_cpu_on = -1; static uint16_t g_cpu_prev = 0;
static void cpu_init() { if (g_cpu_on >= 0) return; char p[700]; path(p, "mods\\turlin_cpu_vs_cpu.txt"); g_cpu_on = GetFileAttributesA(p) != 0xFFFFFFFFu; if (g_cpu_on) { logs("cpu vs cpu: ON from the start (mods\\turlin_cpu_vs_cpu.txt)\r\n"); flush_log(); } }
X86_FUNC(sub_000B9100) { g_gb = base;
    uint32_t brain = ctx.ecx, actor = gptr(brain) ? X86_MEM32(brain + 244u) : 0, had = gptr(brain) ? X86_MEM32(brain + 452u) : 1;
    __imp__sub_000B9100(ctx, base);
    cpu_init();
    if (had || !gptr(actor)) return;
    uint32_t p = X86_MEM32(actor + 780u); if (!gptr(p) || (X86_MEM8(p + 52u) & 4u)) return;      // the game's own CPU fighters stay as they are
    int k = -1; for (int i = 0; i < 8; i++) if (g_cpub[i].brain == brain) k = i;
    if (k < 0) k = (int)(g_cpun++ & 7u);
    g_cpub[k].brain = brain; g_cpub[k].actor = actor; g_cpub[k].saved = 0; g_cpub[k].old = 0; g_cpub[k].gen = g_cpu_on ? 0u : g_cpu_gen;      // made human: switched at its first frame when the mode is on
}
static void cpu_tick(X86Context& ctx, uint8_t* base, uint32_t e) {
    cpu_init();
    if (X86_MEM32(CLOCK) != g_cpu_clock) {
        g_cpu_clock = X86_MEM32(CLOCK);
        uint16_t xb = gl_xpad(), both = (uint16_t)(xb & 0x00C0u), was = (uint16_t)(g_cpu_prev & 0x00C0u); g_cpu_prev = xb;
        if (both == 0x00C0u && was != 0x00C0u) { g_cpu_on = !g_cpu_on; g_cpu_gen++; logs(g_cpu_on ? "cpu vs cpu: ON (both sticks clicked)\r\n" : "cpu vs cpu: OFF (both sticks clicked)\r\n"); flush_log(); }
    }
    for (int i = 0; i < 8; i++) {
        CpuB& b = g_cpub[i]; if (b.actor != e || b.gen == g_cpu_gen) continue;
        if (!gptr(b.brain) || X86_MEM32(b.brain + 244u) != e || !gptr(X86_MEM32(b.brain + 452u))) { b.brain = 0; b.actor = 0; continue; }
        b.gen = g_cpu_gen;
        // v118 (Alex: "When I switch to CPU mode, my character should be level Hard"): the match difficulty (options value
        // [[0x5151D4]+48] -> global 0x515D20, getter sub_0010F170; 0 easy, 1 medium, 2 hard, clamped to 2) is copied at match
        // start into each player slot at +60 (slots 0x4F3B68 and 0x4F3C18 = the fighter's player record [actor+780]: 0x9815E,
        // 0xE376F). A fighter handed to the CPU gets 2 there before its AI is made; the old value comes back with the pad.
        uint32_t p = X86_MEM32(e + 780u); bool slot = p == 0x4F3B68u || p == 0x4F3C18u;
        if (slot) {
            if (g_cpu_on) { if (!b.saved) { b.old = X86_MEM32(p + 60u); b.saved = 1; } X86_MEM32(p + 60u) = 2u; }
            else if (b.saved) { X86_MEM32(p + 60u) = b.old; b.saved = 0; }
        }
        uint32_t a[1] = { g_cpu_on ? 1u : 0u }; gcall(ctx, base, 0, 0x000B93C0u, b.brain, a, 1);
        logs("cpu vs cpu: "); logstr(base, e + 212u); logs(g_cpu_on ? " -> CPU" : " -> pad");
        if (slot) { logs(", difficulty in its slot "); logn(g_cpu_on ? b.old : X86_MEM32(p + 60u)); if (g_cpu_on) logs(" -> 2 (hard)"); logs(", the other slot has "); logn(X86_MEM32((p == 0x4F3B68u ? 0x4F3C18u : 0x4F3B68u) + 60u)); logs(", game setting "); logn(X86_MEM32(0x515D20u)); }
        else { logs(", player record "); logx(p); logs(" is not a known slot: difficulty left alone"); }
        logs("\r\n"); flush_log();
    }
}
static void sf_hits(X86Context& ctx, uint8_t* base, uint32_t e);
static void cg_tick(X86Context& ctx, uint8_t* base, uint32_t actor);
static void gr_tick(X86Context& ctx, uint8_t* base, uint32_t e);

// ---- v174/v175: MK9 blood, the logic (rebuilt from what the All-in-One MK9 Streams preview does; their effects in mods\turlin_blood.nfx) ----
// COLOURS: each blood effect (BL_NAMES) has 6 coloured copies c1_..c7_ (1 green, 2 orange, 3 dark blue, 4 dark red, 6 bright
// green, 7 purple; 0 = the red one, 5 = no blood). A stock fighter's colour comes from its type (actor +0x1BC, as their table:
// Venom 4 -> 3; Human Torch 8 and Solara 18 -> 2, their alternate costume (a model part named *_ALT) 6; Thing 10 and Van Roekel 11
// -> 5; Brigade 12 -> 4; Hazmat 17 -> 1, alternate 7). An added character (entity name plr_<internal>) is red unless its .character
// says "BLOOD <n>" (its type is its template's, so it would otherwise take the template's colour).
// THE HIT (v175): the game's hit-effect spawner sub_00236DB0 (victim, attacker, ..., arg6, arg7, ..., hand kind arg10; ret 0x28):
// while it runs, its victim's colour is used for everything it spawns, and a Magneto victim (type 5) is hit as flesh (his hit class
// +0x1B8 reads 16 during the call, as their "Magneto uses flesh hit effects"). A blade attacker's (types 1 4 6 11 13 14, args 6 and 7 = 1)
// ordinary blood counts as a blade hit.
// World effects (sub_00236480, this = the effect manager 0x53E690; name, owner, position, ...; ret 0x28) take the hit victim's colour,
// else the owner's; in a finisher scene (game [0x4DA278] flag 0x10 at +6, attacker [0x4DB6B4], victim [0x4DB6B0]) the victim's, and
// none at all when the attacker is a stock Wolverine/Spider-Man/Torch/Thing/Roekel/Brigade/Ohm (types 2 3 8 10 11 12 16: their exclusions).
// Effects started on an actor (sub_00214300; name, kind, index; ret 0xC) are coloured only in finisher scenes, as theirs. A finisher
// scene's blood cue (cutscene event 250, value 1: sub_0004BDD0) starts cbVictimBlood on the victim (v175).
// BLADE BLEEDING: clawFlesh (or a blade attacker's bloodSml/bloodBlobSml/hitSweat) starts a wound on the hit victim where it hit: for
// 5 s he drips mka_bodyDrip there every 0.06-0.08 s (0.12-0.16 s dark red); another blade hit restarts it; ordinary hits only splatter.
// BLADE DROPS (v175): clawFlesh also drips mka_bladeDrop off the attacker's blade (markers 3 -> 5, index hand + 2i; 3 blades for a
// claw fighter, controller +0x29 bit 0x10): 2-3 along each blade at once and again 0.16 s later.
// FLOOR (v175): an MK9 streak (partsys seed 0x4D4B4101 + colour) that hits an upward surface (the particle's ray sub_000440D0 from
// the particle bounce sub_0022CB90) stops there, leaves a floor stain (decal 1 = GE_PAR_bloodSpurt, the red splatter, size 0.32-0.50)
// and splashes (mk9_groundSplash); a coloured fighter's streaks splash but leave no stain (the decals can't be tinted here). At most 4 a frame.
// It stops when the fighter dies or is gone, and after a pause or scene change (no tick for 2.5 s).
static const char* const BL_NAMES[] = { "cbVictimBlood", "bloodSml", "bloodBlobSml", "hitSweat", "clawFlesh", "rageHit", "bodyDust", "NISFallHard",
    "NISBloodL", "NISBloodR", "magNISBlood", "nisTestVictimBlood", "nisFaultBloodL", "nisFaultBloodR", "mka_bodyDrip", "mka_bladeDrop",
    "bladeBldTrl1", "bladeBldTrl0", "mka_finisherBurst", "bladeBldTrlL", "bladeBldTrlR", "clawBldTrlL", "clawBldTrlR", "asNISBloodL",
    "asNISBloodR", "dc1NISBlood", "bloodMistMed", "mk9_groundSplash", 0 };
static int g_bl_busy = 0, g_bl_logged = 0, g_bl_flog = 0; static uint32_t g_blmem = 0, g_blring = 0, g_blseed = 0x2545F491u;
static uint32_t g_blhv = 0, g_blha = 0, g_blhk = 0; static int g_blhblade = 0, g_blhcol = -1;      // the hit sub_00236DB0 is spawning now
static int bl_gstr(uint8_t* base, uint32_t s, const char* t) { uint32_t i = 0; for (; t[i]; i++) if (X86_MEM8(s + i) != (uint8_t)t[i]) return 0; return X86_MEM8(s + i) == 0; }
static int bl_name(uint8_t* base, uint32_t s) {      // 0 no, 1 a blood effect, 2 clawFlesh, 3 bloodSml / bloodBlobSml / hitSweat
    if (!gptr(s)) return 0;
    for (int i = 0; BL_NAMES[i]; i++) if (bl_gstr(base, s, BL_NAMES[i])) return i == 4 ? 2 : (i >= 1 && i <= 3 ? 3 : 1);
    return 0;
}
static int bl_fighter(uint8_t* base, uint32_t a) { if (!gptr(a)) return 0; uint8_t k = X86_MEM8(a + 0x10u); return k == 0u || k == 7u; }
static int bl_alt(uint8_t* base, uint32_t actor) {   // a model part whose name has _ALT (their test for the alternate costume)
    uint32_t m = X86_MEM32(actor + 0x1CCu); if (!gptr(m)) return 0;
    uint32_t a = X86_MEM32(m), b = X86_MEM32(m + 0xB4u); if (!gptr(a) || !gptr(b)) return 0;
    uint32_t n = X86_MEM8(a + 4u); if (n < 1u || n > 64u) return 0;
    for (uint32_t i = 0; i < n; i++) {
        uint32_t q = X86_MEM32(b + 4u * i); if (!gptr(q)) continue; q += 0x2Cu;
        for (uint32_t j = 0; j < 48u; j++) {
            uint8_t c = X86_MEM8(q + j); if (!c) break;
            if (c == '_' && (X86_MEM8(q + j + 1) & 0xDFu) == 'A' && (X86_MEM8(q + j + 2) & 0xDFu) == 'L' && (X86_MEM8(q + j + 3) & 0xDFu) == 'T') return 1;
        }
    }
    return 0;
}
static int bl_added(uint8_t* base, uint32_t actor, int* alt = 0) {   // an added character's piece index, or -1 (a stock fighter)
    for (uint32_t o = 0; o < 0x800u; o += 4) {
        if (X86_MEM8(actor + o) != 'p' || X86_MEM8(actor + o + 1) != 'l' || X86_MEM8(actor + o + 2) != 'r' || X86_MEM8(actor + o + 3) != '_') continue;
        char t[40]; int k = 0; for (; k < 39; k++) { t[k] = (char)X86_MEM8(actor + o + 4u + (uint32_t)k); if (!t[k]) break; } t[39] = 0;
        const char* u = t; if ((u[0] | 32) == 'a' && (u[1] | 32) == 'l' && (u[2] | 32) == 't') u += 3;
        for (uint32_t i = 0; i < g_npc; i++) if (s_ieq(t, g_pc[i].internal) || s_ieq(u, g_pc[i].internal)) { if (alt) *alt = !s_ieq(t, g_pc[i].internal); return (int)i; }
        return -1;
    }
    return -1;
}
static int bl_colour(uint8_t* base, uint32_t actor) {
    if (!bl_fighter(base, actor)) return 0;
    int alt = 0, c = bl_added(base, actor, &alt); if (c >= 0) return alt ? g_pc[c].altblood : g_pc[c].blood;
    switch (X86_MEM32(actor + 0x1BCu)) {
        case 4: return 3;
        case 8: case 18: return bl_alt(base, actor) ? 6 : 2;
        case 10: case 11: return 5;
        case 12: return 4;
        case 17: return bl_alt(base, actor) ? 7 : 1;
        default: return 0;
    }
}
static int bl_nis(uint8_t* base, int* col) {      // 0 = not a finisher scene; 1 = one, *col = the colour to use
    uint32_t g = X86_MEM32(0x4DA278u); if (!gptr(g) || !(X86_MEM8(g + 6u) & 0x10u)) return 0;
    uint32_t a = X86_MEM32(0x4DB6B4u), v = X86_MEM32(0x4DB6B0u);
    if (!bl_fighter(base, a)) return 0;
    if (!bl_fighter(base, v)) { *col = 5; return 1; }
    uint32_t ty = X86_MEM32(a + 0x1BCu);
    if (ty >= 2u && ty <= 16u && ((0x4743u >> (ty - 2u)) & 1u) && bl_added(base, a) < 0) { *col = 5; return 1; }
    *col = bl_colour(base, v); return 1;
}
static uint32_t bl_scratch(X86Context& ctx, uint8_t* base) {      // 8 x 96-byte guest buffers, in turn
    if (!g_blmem) g_blmem = guest_malloc(ctx, base, 8u * 96u + 64u);
    if (!g_blmem) return 0;
    return g_blmem + 96u * (g_blring++ & 7u);
}
static uint32_t bl_cname(X86Context& ctx, uint8_t* base, uint32_t name, int col) {   // "c<col>_<name>" in a guest buffer (0 if none)
    uint32_t b = bl_scratch(ctx, base); if (!b) return 0;
    X86_MEM8(b) = 'c'; X86_MEM8(b + 1) = (uint8_t)('0' + col); X86_MEM8(b + 2) = '_';
    uint32_t i = 0; for (; i < 80u; i++) { uint8_t c = X86_MEM8(name + i); X86_MEM8(b + 3 + i) = c; if (!c) break; }
    X86_MEM8(b + 3 + 80) = 0; return b;
}
struct BlWound { uint32_t actor, id34, id50, t0, last; float l[3], cd, floor; int col; };
static BlWound g_bw[8];
struct BlDrop { uint32_t at; float p[3]; int col; };
static BlDrop g_bd[32];
struct BlBlade { uint32_t actor, id34, model, t0; int side, col, done; };      // blade drops: a burst now and one 0.16 s later
static BlBlade g_bb[8];
struct BlStain { int used, col; float p[3], n[3]; };
static BlStain g_bs[16];
static uint32_t g_blframe = 0; static int g_blframe_n = 0;
// v176 (Alex: "no blood is being left on the floor"; v175's log had no streak contacts): the floor is also found by a ray straight
// down from each blood burst / blade burst / every 4th wound drip (sub_000440D0: origin, (0,0,-1), 8 m, mask 0x8000, placement:
// +4 distance, +0x1C normal), and the stain + splash go there when the blood would land. Counters logged every 5 s.
static uint32_t g_bl_now = 0;
struct BlLand { int used, col; float p[3], spread; uint32_t at; float q[3], n[3]; };
static BlLand g_bl_land[24];
static uint32_t g_bld[16], g_bld_was[16], g_bld_seed = 0, g_bld_logat = 0, g_bl_lastland = 0; static float g_bl_lastp[3];
static void bl_land_q(const float* p, int col, float spread, int force) {
    if (!force) {      // one landing per burst (a hit spawns several effects at once)
        float dx = p[0] - g_bl_lastp[0], dy = p[1] - g_bl_lastp[1];
        if (g_bl_lastland && g_bl_now - g_bl_lastland < 150u && dx * dx + dy * dy < 0.09f) return;
    }
    for (int i = 0; i < 24; i++) if (!g_bl_land[i].used) { BlLand& L = g_bl_land[i]; L.used = 1; L.col = col; L.p[0] = p[0]; L.p[1] = p[1]; L.p[2] = p[2]; L.spread = spread; L.at = 0;
        g_bl_lastland = g_bl_now ? g_bl_now : 1u; g_bl_lastp[0] = p[0]; g_bl_lastp[1] = p[1]; g_bld[12]++; return; }
}
// v177: the game's hit points and the particle bounce's frame are on the GUEST STACK, which gptr() refuses (above 0x90000000):
// a stack address within 1 MB of esp counts too. And a floor hit inside a fighter (his collision, ankle to head) is not floor.
static int bl_sptr(X86Context& ctx, uint32_t v) { return v >= 0x10000u && !(v & 3u) && (gptr(v) || v - (ctx.esp - 0x10000u) < 0x110000u); }
static int bl_in_fighter(uint8_t* base, const float* p) {
    for (int i = 0; i < 8; i++) { uint32_t e = g_ckF[i]; if (!gptr(e) || !(X86_MEMF32(e + 0x330u) > 1.f)) continue;
        float dx = p[0] - X86_MEMF32(e + 0xC0u), dy = p[1] - X86_MEMF32(e + 0xC4u), dz = p[2] - X86_MEMF32(e + 0xC8u);
        if (dx * dx + dy * dy < 0.36f && dz > 0.08f && dz < 2.6f) return 1; }
    return 0;
}
static void bl_world(const uint8_t* base, uint32_t actor, const float* l, float* w) {
    for (int k = 0; k < 3; k++) w[k] = X86_MEMF32(actor + 0xC0u + 4u * k) + l[0] * X86_MEMF32(actor + 0x90u + 4u * k) + l[1] * X86_MEMF32(actor + 0xA0u + 4u * k) + l[2] * X86_MEMF32(actor + 0xB0u + 4u * k);
}
static X86Context* g_blctx = 0;
static void bl_arm(uint8_t* base, uint32_t vic, uint32_t pos) {
    if (!bl_sptr(*g_blctx, pos) || !bl_fighter(base, vic) || !(X86_MEMF32(vic + 0x330u) > 0.f) || !(X86_MEMF32(vic + 0x32Cu) > 0.f)) return;
    float p[3] = { X86_MEMF32(pos), X86_MEMF32(pos + 4u), X86_MEMF32(pos + 8u) };
    float d[3] = { p[0] - X86_MEMF32(vic + 0xC0u), p[1] - X86_MEMF32(vic + 0xC4u), p[2] - X86_MEMF32(vic + 0xC8u) };
    if (d[0] * d[0] + d[1] * d[1] + d[2] * d[2] > 16.f) return;      // not on this fighter
    float l[3];
    for (int k = 0; k < 3; k++) {      // the wound in his own frame (their projection, divided by each row's length squared)
        uint32_t r = vic + 0x90u + 0x10u * (uint32_t)k; float rx = X86_MEMF32(r), ry = X86_MEMF32(r + 4u), rz = X86_MEMF32(r + 8u), q = rx * rx + ry * ry + rz * rz;
        if (!(q > 0.0001f) || q > 100.f) return;
        l[k] = (d[0] * rx + d[1] * ry + d[2] * rz) / q;
    }
    int s = -1; for (int i = 0; i < 8 && s < 0; i++) if (g_bw[i].actor == vic) s = i;
    for (int i = 0; i < 8 && s < 0; i++) if (!g_bw[i].actor) s = i;
    if (s < 0) { s = 0; for (int i = 1; i < 8; i++) if ((int32_t)(g_bw[i].t0 - g_bw[s].t0) < 0) s = i; }
    BlWound& w = g_bw[s]; uint32_t now = X86_MEM32(CLOCK);
    if (w.actor != vic) { w.cd = 0.06f; w.floor = X86_MEMF32(vic + 0xC8u); }
    w.actor = vic; w.id34 = X86_MEM32(vic + 0x34u); w.id50 = X86_MEM32(vic + 0x50u); w.t0 = now; w.last = now; w.col = bl_colour(base, vic);
    w.l[0] = l[0]; w.l[1] = l[1]; w.l[2] = l[2]; g_bld[8]++;
    if (g_bl_logged < 12) { g_bl_logged++; logs("blood: blade wound on fighter "); logn(vic); logs(" (colour "); logn((uint32_t)w.col); logs(") for 5 s\r\n"); flush_log(); }
}
X86_EXTERN_FUNC(__imp__sub_00236480);
X86_EXTERN_FUNC(__imp__sub_00214300);
X86_EXTERN_FUNC(__imp__sub_002392B0);
X86_EXTERN_FUNC(__imp__sub_000440D0);
X86_EXTERN_FUNC(__imp__sub_00236DB0);
X86_EXTERN_FUNC(__imp__sub_0004BDD0);
X86_EXTERN_FUNC(__imp__sub_0023A3E0);
X86_EXTERN_FUNC(__imp__sub_00237EE0);
// ---- v178: floor blood stays (Alex: "keep all blood dropped on the field instead of having it disappear") ----
// The decal manager (this 0x53ECA0) keeps 200 decals, 48-byte records at +0x120 (+0 point, +0x10 normal, +0x20 age: -1 for good,
// > 0 fading out, 0 gone; +0x24 size, +0x28 attached object, +0x2C decal type) in a ring (+0x13C). Each add (sub_002392B0) starts
// the decal 30 behind fading (age 5 s), so only the last 30 stains stayed, and the 200th add overwrote the first. Blood decals
// (type 1) now go to the engine's own pools of 200 records (BL_POOLS of them, filled in turn, the oldest replaced only once all
// are full) and never fade; the game's draw (sub_0023A3E0, once per layer) is run over each pool with the pool pointer swapped
// in; the game's clear (sub_00237EE0, at level load) clears them too. A stain on top of one already there (within 8 cm) is not
// added again, so the pools last longer. Other decal types keep the game's pool and its fading.
#define BL_POOLS 8
static uint32_t g_dp[BL_POOLS], g_dp_cur = 0, g_dp_idx = 0, g_dp_kept = 0, g_dp_same = 0; static int g_dp_fail = 0, g_dp_clog = 0;
static uint32_t bl_dpool(X86Context& ctx, uint8_t* base, uint32_t i) {
    if (!g_dp[i]) {
        if (g_dp_fail >= 3) return 0;
        uint32_t p = guest_malloc(ctx, base, 0x2580u);
        if (!p || !gptr(p) || !gptr(p + 0x257Cu)) { g_dp_fail++; logs("blood: no memory for a floor stain pool\r\n"); flush_log(); return 0; }
        for (uint32_t k = 0; k < 0x2580u; k += 4) X86_MEM32(p + k) = 0;
        g_dp[i] = p;
    }
    return g_dp[i];
}
static int bl_dnear(uint8_t* base, const float* p, float r2) {      // a live stain already within sqrt(r2) of p
    for (int i = 0; i < BL_POOLS; i++) { uint32_t q = g_dp[i]; if (!q) continue;
        for (uint32_t k = 0; k < 200u; k++) { uint32_t e = q + 48u * k; if (!X86_MEM32(e + 0x20u)) continue;
            float dx = X86_MEMF32(e) - p[0], dy = X86_MEMF32(e + 4u) - p[1], dz = X86_MEMF32(e + 8u) - p[2];
            if (dx * dx + dy * dy + dz * dz < r2) return 1; } }
    return 0;
}
// sub_002392B0 (this; a1, decal type, point*, normal*, attach, a6, size) ret 0x1C -> 1 added / 0 not
X86_FUNC(sub_002392B0) { g_gb = base;
    const uint32_t D = 0x53ECA0u;
    if (!g_bl || ctx.ecx != D || X86_MEM32(ctx.esp + 8u) != 1u || !X86_MEM32(D + 0x120u)) { __imp__sub_002392B0(ctx, base); return; }
    uint32_t pool = bl_dpool(ctx, base, g_dp_cur);
    if (!pool) { __imp__sub_002392B0(ctx, base); return; }
    uint32_t P = X86_MEM32(D + 0x120u), I = X86_MEM32(D + 0x13Cu), at = g_dp_idx;
    X86_MEM32(D + 0x120u) = pool; X86_MEM32(D + 0x13Cu) = at;
    __imp__sub_002392B0(ctx, base);
    if (ctx.eax) {
        uint32_t f = pool + 48u * ((at + 170u) % 200u) + 0x20u;      // the one 30 behind: no fading
        if (X86_MEM32(f) == 0x40A00000u) X86_MEM32(f) = 0xBF800000u;
        uint32_t ni = X86_MEM32(D + 0x13Cu); if (ni >= 200u) ni = 0;
        g_dp_idx = ni; if (!ni) g_dp_cur = (g_dp_cur + 1u) % BL_POOLS;
        g_dp_kept++;
    }
    X86_MEM32(D + 0x120u) = P; X86_MEM32(D + 0x13Cu) = I;
}
// sub_0023A3E0 (this; layer, batch*) ret 8: draws the decals of that layer
X86_FUNC(sub_0023A3E0) { g_gb = base;
    const uint32_t D = 0x53ECA0u;
    if (!g_bl || ctx.ecx != D || !g_dp[0] || !X86_MEM32(D + 0x120u)) { __imp__sub_0023A3E0(ctx, base); return; }
    uint32_t a[2] = { X86_MEM32(ctx.esp + 4u), X86_MEM32(ctx.esp + 8u) };
    uint32_t P = X86_MEM32(D + 0x120u);
    uint32_t r = gcall(ctx, base, __imp__sub_0023A3E0, 0, D, a, 2);
    for (int i = 0; i < BL_POOLS; i++) { if (!g_dp[i]) continue; X86_MEM32(D + 0x120u) = g_dp[i]; r += gcall(ctx, base, __imp__sub_0023A3E0, 0, D, a, 2); }
    X86_MEM32(D + 0x120u) = P;
    ctx.eax = r; ctx.esp += 12u;
}
// sub_00237EE0 (this): the decal manager's clear (level load)
X86_FUNC(sub_00237EE0) { g_gb = base;
    uint32_t th = ctx.ecx, ret = X86_MEM32(ctx.esp);
    __imp__sub_00237EE0(ctx, base);
    if (th != 0x53ECA0u) return;
    for (int i = 0; i < BL_POOLS; i++) if (g_dp[i]) for (uint32_t k = 0; k < 0x2580u; k += 4) X86_MEM32(g_dp[i] + k) = 0;
    g_dp_cur = 0; g_dp_idx = 0;
    if (g_bl && g_dp_clog < 20) { g_dp_clog++; logs("blood: floor stains cleared (decal clear called from "); logn(ret); logs(")\r\n"); flush_log(); }
}
X86_EXTERN_FUNC(sub_0020A7D0);
static uint8_t g_blsnap[0x340];      // the effect system's scratch (0x53D0F0), kept around our own spawns as theirs did
static void bl_snap(uint8_t* base, int back) { for (uint32_t i = 0; i < 0x340u; i++) { if (back) X86_MEM8(0x53D0F0u + i) = g_blsnap[i]; else g_blsnap[i] = X86_MEM8(0x53D0F0u + i); } }
static void bl_spawn(X86Context& ctx, uint8_t* base, const char* name, int col, const float* p) {
    uint32_t b = bl_scratch(ctx, base); if (!b) return;
    uint32_t k = 0; if (col > 0 && col != 5) { X86_MEM8(b) = 'c'; X86_MEM8(b + 1) = (uint8_t)('0' + col); X86_MEM8(b + 2) = '_'; k = 3; }
    for (uint32_t i = 0; name[i] && k < 70u; i++) X86_MEM8(b + k++) = (uint8_t)name[i];
    X86_MEM8(b + k) = 0;
    X86_MEMF32(b + 80u) = p[0]; X86_MEMF32(b + 84u) = p[1]; X86_MEMF32(b + 88u) = p[2];
    uint32_t a[10] = { b, 0u, b + 80u, 0u, 1u, 0u, 0xC7C34F80u, 0u, 0u, 0u };   // as their drip: name, no owner, position, 0, 1, 0, -99999
    bl_snap(base, 0); g_bl_busy = 1; gcall(ctx, base, __imp__sub_00236480, 0, 0x53E690u, a, 10); g_bl_busy = 0; bl_snap(base, 1);
}
static int bl_blade(X86Context& ctx, uint8_t* base, uint32_t actor, uint32_t idx, float* b0, float* b1) {   // a blade's base and tip (markers 3, 5)
    uint32_t model = X86_MEM32(actor + 0x1CCu); if (!gptr(model)) return 0;
    uint32_t m = bl_scratch(ctx, base); if (!m) return 0;
    uint32_t a[4] = { 3u, idx, m, actor + 0x90u };
    if (!gcall(ctx, base, sub_0020A7D0, 0, model, a, 4)) return 0;
    b0[0] = X86_MEMF32(m); b0[1] = X86_MEMF32(m + 4u); b0[2] = X86_MEMF32(m + 8u);
    a[0] = 5u; a[2] = m + 16u;
    if (!gcall(ctx, base, sub_0020A7D0, 0, model, a, 4)) return 0;
    b1[0] = X86_MEMF32(m + 16u); b1[1] = X86_MEMF32(m + 20u); b1[2] = X86_MEMF32(m + 24u);
    for (int k = 0; k < 3; k++) if (!(b0[k] < 100000.f && b0[k] > -100000.f && b1[k] < 100000.f && b1[k] > -100000.f)) return 0;
    float dx = b1[0] - b0[0], dy = b1[1] - b0[1], dz = b1[2] - b0[2], q = dx * dx + dy * dy + dz * dz;
    return q > 0.0025f && q < 16.f;
}
static void bl_blade_drops(X86Context& ctx, uint8_t* base, const BlBlade& B) {      // their f_22f900
    uint32_t ctl = X86_MEM32(B.actor + 0x3ECu); int blades = 1;
    if (gptr(ctl) && (X86_MEM8(ctl + 0x29u) & 0x10u)) blades = 3;
    for (int i = 0; i < blades; i++) {
        float b0[3], b1[3]; if (!bl_blade(ctx, base, B.actor, (uint32_t)(B.side + 2 * i), b0, b1)) continue;
        if (i == 0) g_bld[9]++;
        float dx = b1[0] - b0[0], dy = b1[1] - b0[1], dz = b1[2] - b0[2];
        int n = (dx * dx + dy * dy + dz * dz > 0.3025f) ? 3 : 2; if (B.col == 4) n = 1;
        for (int k = 0; k < n; k++) {
            g_blseed = g_blseed * 0x19660Du + 0x3C6EF35Fu;
            float f = ((float)k + 0.25f + (float)(g_blseed % 501u) * 0.001f) / (float)n;
            float p[3] = { b0[0] + dx * f, b0[1] + dy * f, b0[2] + dz * f };
            bl_spawn(ctx, base, "mka_bladeDrop", B.col, p);
            if (k == 0 && i == 0) bl_land_q(p, B.col, 0.05f, 1);
        }
    }
}
static void bl_blade_arm(X86Context& ctx, uint8_t* base, uint32_t att, uint32_t vic, uint32_t pos, uint32_t kind) {
    if (!bl_fighter(base, att) || !gptr(X86_MEM32(att + 0x1CCu))) return;
    uint32_t now = X86_MEM32(CLOCK);
    for (int i = 0; i < 8; i++) if (g_bb[i].actor == att && now - g_bb[i].t0 < 100u) return;      // one burst a 0.1 s
    int side;
    if (kind >= 1u && kind <= 6u) side = 2 - (int)(kind & 1u);
    else {      // the hand whose blade is nearer the hit
        side = 0; float best = 16.f;
        if (!bl_sptr(ctx, pos)) return;
        for (int h = 1; h <= 2; h++) { float b0[3], b1[3]; if (!bl_blade(ctx, base, att, (uint32_t)h, b0, b1)) continue;
            float mx = (b0[0] + b1[0]) * 0.5f - X86_MEMF32(pos), my = (b0[1] + b1[1]) * 0.5f - X86_MEMF32(pos + 4u), mz = (b0[2] + b1[2]) * 0.5f - X86_MEMF32(pos + 8u), q = mx * mx + my * my + mz * mz;
            if (q < best) { best = q; side = h; } }
        if (!side) return;
    }
    int s = 0; for (int i = 1; i < 8; i++) if ((int32_t)(g_bb[i].t0 - g_bb[s].t0) < 0) s = i;
    BlBlade& B = g_bb[s]; B.actor = att; B.id34 = X86_MEM32(att + 0x34u); B.model = X86_MEM32(att + 0x1CCu); B.t0 = now; B.side = side; B.col = bl_colour(base, vic); B.done = 0;
}
static void bl_lands(X86Context& ctx, uint8_t* base, uint32_t now) {
    int rays = 0;
    for (int i = 0; i < 24; i++) {
        BlLand& L = g_bl_land[i]; if (!L.used) continue;
        if (!L.at) {      // find the floor below (2 rays a frame at most)
            if (rays >= 2) continue; rays++;
            uint32_t m = bl_scratch(ctx, base); if (!m) { L.used = 0; continue; }
            g_blseed = g_blseed * 0x19660Du + 0x3C6EF35Fu; float ox = L.spread * ((float)(g_blseed % 201u) * 0.01f - 1.f);
            g_blseed = g_blseed * 0x19660Du + 0x3C6EF35Fu; float oy = L.spread * ((float)(g_blseed % 201u) * 0.01f - 1.f);
            X86_MEMF32(m) = L.p[0] + ox; X86_MEMF32(m + 4u) = L.p[1] + oy; X86_MEMF32(m + 8u) = L.p[2] + 0.05f; X86_MEM32(m + 12u) = 0;
            X86_MEM32(m + 16u) = 0; X86_MEM32(m + 20u) = 0; X86_MEM32(m + 24u) = 0xBF800000u; X86_MEM32(m + 28u) = 0;
            uint32_t pl = m + 32u; for (uint32_t k = 0; k < 0x40u; k += 4) X86_MEM32(pl + k) = 0;
            X86_MEM32(pl + 0x1Cu) = 0x3F800000u; X86_MEM32(pl + 0x2Cu) = 0x3F800000u;
            float range = 8.f, d = 0.f, total = 0.f; uint32_t rb; __builtin_memcpy(&rb, &range, 4);
            uint32_t hit = 0;
            for (int tries = 0; tries < 4; tries++) {      // a hit inside a fighter: go on from just under it
                for (uint32_t k = 0; k < 0x40u; k += 4) X86_MEM32(pl + k) = 0;
                X86_MEM32(pl + 0x1Cu) = 0x3F800000u; X86_MEM32(pl + 0x2Cu) = 0x3F800000u;
                uint32_t ra[9] = { m, m + 16u, rb, 0x8000u, pl, 0u, 0u, 0u, 0u };
                hit = gcall(ctx, base, __imp__sub_000440D0, 0, 0, ra, 9);
                d = X86_MEMF32(pl + 4u);
                if (!hit || !(d >= 0.f) || !(d < 8.f)) { hit = 0; break; }
                float hp[3] = { X86_MEMF32(m), X86_MEMF32(m + 4u), X86_MEMF32(m + 8u) - d };
                if (!bl_in_fighter(base, hp)) { total += d; break; }
                total += d + 0.1f; X86_MEMF32(m + 8u) = hp[2] - 0.1f; hit = 0; g_bld[3]++;
            }
            d = total;
            if (!hit || !(d < 8.f)) { g_bld[13]++; L.used = 0; continue; }
            g_bld[11]++;
            float nx = X86_MEMF32(pl + 0x1Cu), ny = X86_MEMF32(pl + 0x20u), nz = X86_MEMF32(pl + 0x24u), q = nx * nx + ny * ny + nz * nz;
            if (!(q > 0.5f && q < 1.5f) || !(nz > 0.35f)) { nx = 0.f; ny = 0.f; nz = 1.f; }
            L.q[0] = L.p[0] + ox; L.q[1] = L.p[1] + oy; L.q[2] = L.p[2] + 0.05f - d + 0.005f; L.n[0] = nx; L.n[1] = ny; L.n[2] = nz;
            float h = d; if (h < 0.f) h = 0.f;
            float t = (-1.4f + __builtin_sqrtf(1.96f + 27.f * h)) / 13.5f;      // 1.4 m/s down, gravity 13.5 (the MK9 drops)
            L.at = now + (uint32_t)(t * 1000.f) + 1u;
            continue;
        }
        if ((int32_t)(now - L.at) < 0) continue;
        L.used = 0;
        if (now - L.at > 1000u) continue;
        for (int k = 0; k < 16; k++) if (!g_bs[k].used) { BlStain& S = g_bs[k]; S.used = 1; S.col = L.col; for (int j = 0; j < 3; j++) { S.p[j] = L.q[j]; S.n[j] = L.n[j]; } break; }
    }
}
static uint32_t g_bl_lasttick = 0;
static void bl_tick(X86Context& ctx, uint8_t* base, uint32_t e) {
    if (!g_bl) return;
    uint32_t now = X86_MEM32(CLOCK); float dt = X86_MEMF32(DT); g_bl_now = now;
    if (now != g_bl_lasttick) {      // once a frame: drips reaching the floor, floor stains, blade drop bursts
        g_bl_lasttick = now;
        for (int i = 0; i < 32; i++) {
            BlDrop& d = g_bd[i]; if (!d.at || (int32_t)(now - d.at) < 0) continue;
            uint32_t at = d.at; d.at = 0;
            if (now - at < 1000u) bl_spawn(ctx, base, "mk9_groundSplash", d.col, d.p);
        }
        bl_lands(ctx, base, now);
        if (now - g_bld_logat > 5000u) { g_bld_logat = now; int ch = 0; g_bld[14] = g_dp_kept; g_bld[15] = g_dp_same; for (int i = 0; i < 16; i++) ch |= g_bld[i] != g_bld_was[i];
            if (ch) { static const char* const NM[16] = { "streak rays", "ray hits", "MK9 streaks", "on a floor / skipped a fighter", "particle bounces", "hits", "blood effects", "clawFlesh", "wounds", "blade bursts", "stains", "floor rays hit", "landings", "floor rays missed", "stains kept", "stains already there" };
                logs("blood:"); for (int i = 0; i < 16; i++) { logs(" "); logs(NM[i]); logs(" "); logn(g_bld[i]); g_bld_was[i] = g_bld[i]; } logs(" (last bounce seed "); logn(g_bld_seed); logs(")\r\n"); flush_log(); } }
        for (int i = 0; i < 16; i++) {
            BlStain& s = g_bs[i]; if (!s.used) continue; s.used = 0;
            if ((s.col == 0 || s.col == 4) && X86_MEM32(0x53EDC0u) && bl_dnear(base, s.p, 0.0064f)) g_dp_same++;
            else if ((s.col == 0 || s.col == 4) && X86_MEM32(0x53EDC0u)) {      // the decal: sub_002392B0 (this 0x53ECA0; 0, decal 1, point*, normal*, 0, 0, size) ret 0x1C
                uint32_t b = bl_scratch(ctx, base);
                if (b) {
                    for (int k = 0; k < 3; k++) { X86_MEMF32(b + 4u * (uint32_t)k) = s.p[k]; X86_MEMF32(b + 16u + 4u * (uint32_t)k) = s.n[k]; }
                    g_blseed = g_blseed * 0x19660Du + 0x3C6EF35Fu;
                    float sz = ((float)(g_blseed % 19u) * 0.01f + 0.32f) * (s.col == 4 ? 0.65f : 1.f);
                    uint32_t a[7]; a[0] = 0u; a[1] = 1u; a[2] = b; a[3] = b + 16u; a[4] = 0u; a[5] = 0u; float* fs = (float*)&a[6]; *fs = sz;
                    if (gcall(ctx, base, sub_002392B0, 0, 0x53ECA0u, a, 7)) g_bld[10]++;
                }
            }
            bl_spawn(ctx, base, "mk9_groundSplash", s.col, s.p);
        }
        for (int i = 0; i < 8; i++) {
            BlBlade& B = g_bb[i]; if (!B.actor || B.done >= 2) continue;
            if (!bl_fighter(base, B.actor) || X86_MEM32(B.actor + 0x34u) != B.id34 || X86_MEM32(B.actor + 0x1CCu) != B.model || now - B.t0 > 400u || !(X86_MEMF32(B.actor + 0x32Cu) > 0.f)) { B.done = 2; continue; }
            if (B.done == 0) { bl_blade_drops(ctx, base, B); B.done = 1; }
            else if (now - B.t0 >= 160u) { bl_blade_drops(ctx, base, B); B.done = 2; }
        }
    }
    for (int i = 0; i < 8; i++) {
        BlWound& w = g_bw[i]; if (w.actor != e) continue;
        if (!bl_fighter(base, e) || X86_MEM32(e + 0x34u) != w.id34 || X86_MEM32(e + 0x50u) != w.id50 || now - w.last > 2500u || now - w.t0 >= 5000u
            || !(X86_MEMF32(e + 0x32Cu) > 0.f) || !(X86_MEMF32(e + 0x330u) > 0.f) || (X86_MEM8(e + 0x315u) & 1u) || w.col == 5) { w.actor = 0; continue; }
        if (w.last == now) continue;
        w.last = now;
        if (!(dt > 0.f) || dt > 0.25f) continue;
        float z = X86_MEMF32(e + 0xC8u); if (z < w.floor) w.floor = z;
        w.cd -= dt; if (w.cd > 0.f) continue;
        g_blseed = g_blseed * 0x19660Du + 0x3C6EF35Fu;
        float iv = ((float)(g_blseed % 21u) * 0.001f + 0.06f) * (w.col == 4 ? 2.f : 1.f);
        w.cd += iv; if (w.cd < 0.f) w.cd = 0.06f;
        float p[3]; bl_world(base, e, w.l, p);
        bl_spawn(ctx, base, "mka_bodyDrip", w.col, p);
        if (((g_blseed >> 8) & 3u) == 0u) bl_land_q(p, w.col, 0.03f, 1);
    }
}
// v196: without the blood add-on, ImperfectLab's own copies of the game's blood effects (<internal>.blood), for the fighter being hit
// (sub_00236DB0) or finished: the blood trail that starts on the attacker's blade is the victim's too.
static void blc_swap(X86Context& ctx, uint8_t* base) {
    uint32_t v = g_blhv;
    if (!v) { uint32_t g = X86_MEM32(0x4DA278u); if (!gptr(g) || !(X86_MEM8(g + 6u) & 0x10u)) return; v = X86_MEM32(0x4DB6B0u); }
    uint32_t name = X86_MEM32(ctx.esp + 4u); if (!gptr(name) || !bl_fighter(base, v)) return;
    char t[32]; uint32_t k = 0; for (; k < 31u; k++) { t[k] = (char)X86_MEM8(name + k); if (!t[k]) break; } t[31] = 0;
    int known = 0; for (uint32_t c = 0; c < g_npc && !known; c++) for (int i = 0; i < g_blcn[c]; i++) if (s_ieq(t, g_blc[c][i][0])) { known = 1; break; }
    if (!known) return;
    int alt = 0, c = bl_added(base, v, &alt); if (c < 0) return;
    for (int i = 0; i < g_blcn[c]; i++) {
        if (!s_ieq(t, g_blc[c][i][0])) continue;
        const char* to = g_blc[c][i][alt ? 2 : 1]; uint32_t b = bl_scratch(ctx, base); if (!b) return;
        for (k = 0; k < 32u; k++) { X86_MEM8(b + k) = (uint8_t)to[k]; if (!to[k]) break; }
        X86_MEM32(ctx.esp + 4u) = b;
        if (g_blc_logged < 6) { g_blc_logged++; logs("blood: "); logs(t); logs(" -> "); logs(to); logs(" ("); logs(g_pc[c].internal); logs(alt ? ", alternate costume)\r\n" : ")\r\n"); flush_log(); }
        return;
    }
}
X86_FUNC(sub_00236480) { g_gb = base;
    if (!g_bl && g_blc_any) blc_swap(ctx, base);
    if (g_bl && !g_bl_busy) {
        uint32_t name = X86_MEM32(ctx.esp + 4u), owner = X86_MEM32(ctx.esp + 8u), pos = X86_MEM32(ctx.esp + 12u);
        int kind = bl_name(base, name);
        if (kind) {
            int col = 0;
            if (!bl_nis(base, &col)) col = g_blhcol >= 0 ? g_blhcol : bl_colour(base, owner);
            if (col == 5) { ctx.eax = 0; ctx.esp += 0x2Cu; return; }
            g_bld[6]++; if (kind == 2) g_bld[7]++;
            if (bl_sptr(ctx, pos) && !bl_gstr(base, name, "mk9_groundSplash")) { float lp[3] = { X86_MEMF32(pos), X86_MEMF32(pos + 4u), X86_MEMF32(pos + 8u) };
                if (lp[0] < 100000.f && lp[0] > -100000.f && lp[1] < 100000.f && lp[1] > -100000.f && lp[2] < 100000.f && lp[2] > -100000.f) bl_land_q(lp, col, 0.6f, 0); }
            if (kind == 2 || (kind == 3 && g_blhblade)) {
                uint32_t vic = g_blhv ? g_blhv : owner;
                g_blctx = &ctx; bl_arm(base, vic, pos);
                if (kind == 2 && g_blha) bl_blade_arm(ctx, base, g_blha, vic, pos, g_blhk);
            }
            if (col) { uint32_t c = bl_cname(ctx, base, name, col); if (c) X86_MEM32(ctx.esp + 4u) = c; }
        }
    }
    __imp__sub_00236480(ctx, base);
}
X86_FUNC(sub_00214300) { g_gb = base;
    if (!g_bl && g_blc_any) blc_swap(ctx, base);
    if (g_bl && !g_bl_busy) {
        uint32_t name = X86_MEM32(ctx.esp + 4u);
        int col = 0;
        if (bl_name(base, name) && bl_nis(base, &col)) {
            if (col == 5) { ctx.eax = 0; ctx.esp += 0x10u; return; }
            if (col) { uint32_t c = bl_cname(ctx, base, name, col); if (c) X86_MEM32(ctx.esp + 4u) = c; }
        }
    }
    __imp__sub_00214300(ctx, base);
}
// v175: the hit-effect spawner: (victim, attacker, a3, a4, a5, a6, a7, a8, a9, hand kind) ret 0x28
X86_FUNC(sub_00236DB0) { g_gb = base;
    if (!g_bl) {
        uint32_t was = g_blhv, v = g_blc_any ? X86_MEM32(ctx.esp + 8u) : 0; g_blhv = v && bl_fighter(base, v) ? v : 0;
        __imp__sub_00236DB0(ctx, base); g_blhv = was; return;
    }
    uint32_t pv = g_blhv, pa = g_blha, pk = g_blhk; int pb = g_blhblade, pc = g_blhcol;
    uint32_t vic = X86_MEM32(ctx.esp + 8u), att = X86_MEM32(ctx.esp + 12u); g_bld[5]++;
    g_blhv = bl_fighter(base, vic) ? vic : 0; g_blha = bl_fighter(base, att) ? att : 0; g_blhk = X86_MEM32(ctx.esp + 0x28u);
    g_blhcol = g_blhv ? bl_colour(base, g_blhv) : -1;
    g_blhblade = 0;
    if (g_blha && X86_MEM32(ctx.esp + 0x18u) == 1u && X86_MEM32(ctx.esp + 0x1Cu) == 1u) {
        uint32_t t = X86_MEM32(g_blha + 0x1BCu);
        g_blhblade = (t >= 1u && t <= 13u && ((0x1429u >> (t - 1u)) & 1u)) || t == 14u;
    }
    uint32_t mag = 0, was = 0;
    if (g_blhv && X86_MEM32(g_blhv + 0x1BCu) == 5u && bl_added(base, g_blhv) < 0) { mag = g_blhv; was = X86_MEM32(mag + 0x1B8u); X86_MEM32(mag + 0x1B8u) = 16u; }
    __imp__sub_00236DB0(ctx, base);
    if (mag) X86_MEM32(mag + 0x1B8u) = was;
    g_blhv = pv; g_blha = pa; g_blhk = pk; g_blhblade = pb; g_blhcol = pc;
}
// v175: the finisher blood cue (cutscene event 250 with value 1) -> cbVictimBlood on the victim (their f_108490)
X86_FUNC(sub_0004BDD0) { g_gb = base;
    if (g_bl && !g_bl_busy && X86_MEM32(ctx.esp + 0xCu) == 0xFAu && X86_MEM32(ctx.esp + 0x14u) == 1u) {
        int col = 0; uint32_t v = X86_MEM32(0x4DB6B0u);
        if (bl_nis(base, &col) && col != 5 && bl_fighter(base, v)) {
            uint32_t b = bl_scratch(ctx, base);
            if (b) {
                const char* nm = "cbVictimBlood"; uint32_t k = 0;
                if (col) { X86_MEM8(b) = 'c'; X86_MEM8(b + 1) = (uint8_t)('0' + col); X86_MEM8(b + 2) = '_'; k = 3; }
                for (uint32_t i = 0; nm[i]; i++) X86_MEM8(b + k++) = (uint8_t)nm[i];
                X86_MEM8(b + k) = 0;
                uint32_t a[3] = { b, 0xFFu, 0xFFu };
                bl_snap(base, 0); g_bl_busy = 1; gcall(ctx, base, __imp__sub_00214300, 0, v, a, 3); g_bl_busy = 0; bl_snap(base, 1);
            }
        }
    }
    __imp__sub_0004BDD0(ctx, base);
}
X86_EXTERN_FUNC(__imp__sub_0022CB90);
static uint32_t g_bnc_ps = 0, g_bnc_ebp = 0;
X86_FUNC(sub_0022CB90) { g_gb = base;
    if (!g_bl) { __imp__sub_0022CB90(ctx, base); return; }
    g_bld[4]++; if (gptr(ctx.ecx)) g_bld_seed = X86_MEM32(ctx.ecx + 0x188u);
    uint32_t ps = g_bnc_ps, eb = g_bnc_ebp; g_bnc_ps = ctx.ecx; g_bnc_ebp = ctx.esp - 4u;      // its frame: push ebp; mov ebp, esp
    __imp__sub_0022CB90(ctx, base);
    g_bnc_ps = ps; g_bnc_ebp = eb;
}
// v175: a particle's ray (from the particle bounce sub_0022CB90, return 0x22CC53): an MK9 streak hitting an upward surface stops
// and leaves a floor stain + splash (queued for the frame tick). After the ray the bounce's frame holds the surface normal at its
// esp+0x60 (esp = ours + 0x2C), its particle at [ebp+0xC] (+0x10 position, +0x24 life), its particle system in edi (+0x188 the seed).
X86_FUNC(sub_000440D0) { g_gb = base;
    uint32_t ret = X86_MEM32(ctx.esp), esp0 = ctx.esp;
    __imp__sub_000440D0(ctx, base);
    if (!g_bl || ret != 0x22CC53u) return;
    g_bld[0]++; if (!ctx.eax) return; g_bld[1]++;
    uint32_t ps = g_bnc_ps, ebp = g_bnc_ebp; if (!gptr(ps) || !bl_sptr(ctx, ebp)) return;
    uint32_t seed = X86_MEM32(ps + 0x188u) - 0x4D4B4101u; if (seed >= 8u || seed == 5u) return; g_bld[2]++;
    uint32_t pt = X86_MEM32(ebp + 0xCu); if (!gptr(pt) || X86_MEM32(ebp + 0x14u) != pt || X86_MEM32(ebp + 0x10u) != pt + 0x10u) return;
    if (!(X86_MEMF32(pt + 0x24u) > 0.f)) return;
    uint32_t nrm = esp0 + 0x2Cu + 0x60u;
    float nx = X86_MEMF32(nrm), ny = X86_MEMF32(nrm + 4u), nz = X86_MEMF32(nrm + 8u), q = nx * nx + ny * ny + nz * nz;
    if (!(nz > 0.35f) || !(q > 0.5f) || !(q < 1.5f)) return; g_bld[3]++;
    float p[3] = { X86_MEMF32(pt + 0x10u), X86_MEMF32(pt + 0x14u), X86_MEMF32(pt + 0x18u) };
    for (int k = 0; k < 3; k++) if (!(p[k] < 100000.f && p[k] > -100000.f)) return;
    if (bl_in_fighter(base, p)) return;      // on a fighter (a shoulder), not the floor: it bounces on as the game does
    X86_MEMF32(pt + 0x24u) = 0.f; X86_MEM32(pt + 0x2Cu) = 0; X86_MEM32(pt + 8u) = 0; X86_MEM32(pt + 4u) = 0; X86_MEM32(pt) = 0;   // it stops (as theirs)
    uint32_t now = X86_MEM32(CLOCK); if (now != g_blframe) { g_blframe = now; g_blframe_n = 0; }
    if (g_blframe_n >= 4) return; g_blframe_n++;
    for (int i = 0; i < 16; i++) if (!g_bs[i].used) {
        BlStain& s = g_bs[i]; s.used = 1; s.col = (int)seed; s.p[0] = p[0]; s.p[1] = p[1]; s.p[2] = p[2] + 0.005f; s.n[0] = nx; s.n[1] = ny; s.n[2] = nz;
        if (g_bl_flog < 6) { g_bl_flog++; logs("blood: a streak reached the floor (colour "); logn(seed); logs(")\r\n"); flush_log(); }
        break;
    }
}
// ---- v182: things held up by supports (Alex: "The glass screens should break if one of the side supports gets picked up or knocked
// over ... not consistent with the behavior of the screens in the story mode stage") ----
// A stage's .nsa can carry the line (a comment to the game):   ;turlin supports <breaks> <support> <metres>
// Every object whose model name has <breaks> (the Avengers Lab's console screens, "consolepanel") is held up by the objects whose model
// name has <support> ("consolestand") within <metres> of it when the stage starts. When one of them is picked up, knocked over (moved
// 35 cm / tipped past 30 degrees from where it stood) or broken, the held object breaks the game's own way (sub_000A65E0 (12, 0,
// 0, 0, 0), as the cage roof); a support's own break is seen in the break hook. Objects are found in the game's entity list (sub_00064700 walks it calling sub_00063EB0 on each),
// so every copy of a model counts, not only the first (the stage-object hook sees each model once).
struct SupRule { char brk[32], sup[32]; float r2; };
static SupRule g_sr[8]; static int g_srn = 0;
static uint32_t g_so_frame = 0, g_so_seen = 0, g_so_t0 = 0;
static uint32_t g_so_skip[256], g_so_skipm[256];
__attribute__((noinline)) static void sup_init(const uint8_t* txt, uint32_t len) {
    g_srn = 0; static const char KEY[] = ";turlin supports ";
    for (uint32_t i = 0; i < len; ) {
        uint32_t e = i; while (e < len && txt[e] != '\n' && txt[e] != '\r') e++;
        uint32_t k = 0; while (KEY[k] && i + k < e && up((char)txt[i + k]) == up(KEY[k])) k++;
        if (!KEY[k] && g_srn < 8) {
            char w[3][32]; int nw = 0; uint32_t q = i + k;
            while (q < e && nw < 3) {
                while (q < e && (txt[q] == ' ' || txt[q] == '\t')) q++;
                uint32_t c = 0; while (q < e && txt[q] != ' ' && txt[q] != '\t' && c < 31) { char ch = (char)txt[q++]; if (ch >= 'A' && ch <= 'Z') ch = (char)(ch + 32); w[nw][c++] = ch; }
                while (q < e && txt[q] != ' ' && txt[q] != '\t') q++;
                w[nw][c] = 0; if (c) nw++;
            }
            float r = 0.f, sc = 1.f; int dot = 0; for (const char* c = nw > 2 ? w[2] : ""; *c; c++) { if (*c == '.') dot = 1; else if (*c >= '0' && *c <= '9') { if (dot) { sc *= 0.1f; r += (float)(*c - '0') * sc; } else r = r * 10.f + (float)(*c - '0'); } }
            if (nw == 3 && r > 0.f && r < 50.f) {
                SupRule& R = g_sr[g_srn++]; scpy(R.brk, w[0], 32); scpy(R.sup, w[1], 32); R.r2 = r * r;
                logs("supports: objects named *"); logs(R.brk); logs("* break when a *"); logs(R.sup); logs("* within "); gl_logf(r); logs(" m of them is moved, tipped, broken or gone\r\n");
            }
        }
        i = e; while (i < len && (txt[i] == '\n' || txt[i] == '\r')) i++;
    }
}
// v182b (Alex's v182 test: the stand went, the screen still floated): the console screen's model has no broken pieces (the game's
// break made 0), so when the game's break gives nothing the engine does it: the glass-wall shatter (glassWallFX: shards, dust and the
// glass sound) where the screen was, and the screen goes (parked 500 m under the floor), with any small light marker ("turlight_")
// within 1.5 m of it (the screen's own glow).
// v182c: v182b crashed: the game broke and freed a screen on its own (a thrown fighter), then a stand went and the engine broke the
// freed screen (flags 0xDDDDDDDD). Now every object is checked alive before it is touched (not freed, not dying (+0x3C 0x1000000), same
// model, seen in the world list lately), and the engine's shatter takes the screen (and its light marker) out with the game's own
// remove (sub_000ABAC0(this, 0, 0) ret 8: marks it dying, the world frees it later) instead of moving it 500 m down.
static bool so_freed(uint8_t* base, const SupObj& B) {
    uint32_t o = B.obj; if (!gptr(o)) return true;
    uint32_t f = X86_MEM32(o + 0x3Cu);
    if (f == 0xDDDDDDDDu || X86_MEM32(o + 672u) == 0xDDDDDDDDu || (f & 0x1000000u)) return true;
    return sh_model(base, o) != B.model;
}
static bool so_dead_ptr(uint8_t* base, uint32_t t) {
    if (!gptr(t)) return true; uint32_t f = X86_MEM32(t + 0x3Cu);
    return f == 0xDDDDDDDDu || X86_MEM32(t + 672u) == 0xDDDDDDDDu || (f & 0x1000000u);
}
static void so_remove(X86Context& ctx, uint8_t* base, uint32_t o) {
    if (so_dead_ptr(base, o)) return;
    uint32_t a2[2] = { 0u, 0u }; gcall(ctx, base, 0, 0xABAC0u, o, a2, 2);
}
static void sup_break(X86Context& ctx, uint8_t* base, SupObj& B, const char* why, uint32_t by) {
    B.broke = 1;
    uint32_t o = B.obj; if (so_freed(base, B)) return;
    { char hn[48]; sh_name(base, B.model, hn);      // v183: a light marker held up (the Church's candle lights on their candelabras): it just goes out
      if (sh_has(hn, "turlight_")) {
          for (uint32_t i = 0; i < 96u; i++) if (g_tl[i] == o) g_tl[i] = 0;
          g_cd_dead_add(o);
          so_remove(ctx, base, o);
          if (g_so_log < 60) { g_so_log++; logs("supports: light "); logs(hn); logs(" went out: its support "); logx(by); logs(" was "); logs(why); logs("\r\n"); flush_log(); }
          return;
      } }
    uint32_t n = 0;
    if (X86_MEM32(o + 672u) & 64u) {
        g_shOn = 1; g_shN = 0;
        uint32_t b5[5] = { 12u, 0, 0, 0, 0 }; gcall(ctx, base, sub_000A65E0, 0, o, b5, 5);
        g_shOn = 0; n = g_shN; g_shN = 0;
    }
    int lights = 0;
    if (!n && !so_freed(base, B)) {      // no pieces: shatter it ourselves
        float at[3] = { X86_MEMF32(o + 192u), X86_MEMF32(o + 196u), X86_MEMF32(o + 200u) };
        if (sh_ok(at[0]) && sh_ok(at[1]) && sh_ok(at[2])) {
            bl_spawn(ctx, base, "glassWallFX", 0, at);
            for (uint32_t i = 0; i < 96u; i++) { uint32_t t = g_tl[i]; if (!t) continue; if (so_dead_ptr(base, t)) { g_tl[i] = 0; continue; }
                float dx = X86_MEMF32(t + 192u) - at[0], dy = X86_MEMF32(t + 196u) - at[1], dz = X86_MEMF32(t + 200u) - at[2];
                if (dx * dx + dy * dy < 1.5f * 1.5f && dz > -3.f && dz < 3.f) { g_tl[i] = 0; so_remove(ctx, base, t); lights++; } }
        }
        so_remove(ctx, base, o);
    }
    if (g_so_log < 60) { g_so_log++; logs("supports: object "); logx(o); logs(n ? " broke (" : " shattered by the engine (the game's break made "); logn(n); logs(n ? " pieces)" : " pieces; ");
        if (!n) { logn((uint32_t)lights); logs(" light marker(s) removed)"); } logs(": its support "); logx(by); logs(" was "); logs(why); logs("\r\n"); flush_log(); }
}
static void sup_tick(X86Context& ctx, uint8_t* base, uint32_t e) {
    if (!g_srn || !gptr(e)) return;
    uint32_t now = X86_MEM32(CLOCK);
    if (now < g_so_seen || (g_so_seen && now - g_so_seen > 3000u)) { g_son = 0; g_so_paired = 0; g_so_t0 = 0; for (int i = 0; i < 256; i++) g_so_skip[i] = 0; }      // a new stage / match
    if (now != g_so_frame) {      // once a frame: pair, then check every support
        g_so_frame = now;
        if (!g_so_paired && g_son && g_so_t0 && now - g_so_t0 > 600u) {
            g_so_paired = 1; int np = 0;
            for (int i = 0; i < g_son; i++) { SupObj& B = g_so[i]; if (B.kind != 1) continue; B.nsup = 0;
                for (int j = 0; j < g_son && B.nsup < 4; j++) { SupObj& S = g_so[j]; if (S.kind != 2 || S.rule != B.rule) continue;
                    float dx = S.p0[0] - B.p0[0], dy = S.p0[1] - B.p0[1], dz = S.p0[2] - B.p0[2];
                    if (dx * dx + dy * dy + dz * dz <= g_sr[B.rule].r2) B.sup[B.nsup++] = (int16_t)j; }
                if (B.nsup) np++; }
            logs("supports: "); logn((uint32_t)np); logs(" held object(s) paired with their supports ("); logn((uint32_t)g_son); logs(" objects listed)\r\n"); flush_log();
        }
        if (g_so_paired) for (int i = 0; i < g_son; i++) {
            SupObj& B = g_so[i]; if (B.kind != 1 || B.broke || !B.nsup) continue;
            if (so_freed(base, B)) { B.broke = 1; if (g_so_log < 60) { g_so_log++; logs("supports: object "); logx(B.obj); logs(" went on its own (the game broke or removed it)\r\n"); flush_log(); } continue; }
            if (now - B.last > 400u) continue;      // not in the world list lately: leave it alone
            for (int k = 0; k < B.nsup; k++) { SupObj& S = g_so[B.sup[k]];
                if (!S.gone && so_freed(base, S)) S.gone = 4;
                const char* why = S.gone == 1 ? "moved" : S.gone == 2 ? "tipped over" : S.gone == 3 ? "broken" : S.gone == 4 ? "destroyed" : 0;
                if (why) { sup_break(ctx, base, B, why, S.obj); break; } }
        }
    }
    g_so_seen = now;
    uint32_t model = sh_model(base, e); if (!model) return;
    for (int i = 0; i < g_son; i++) if (g_so[i].obj == e) {
        SupObj& S = g_so[i];
        if (S.model != model) { if (S.kind == 2 && !S.gone) S.gone = 3; return; }      // a new model: broken (its pieces)
        S.last = now;
        if (S.kind == 2 && !S.gone && g_so_paired) {
            float x = X86_MEMF32(e + 192u), y = X86_MEMF32(e + 196u), z = X86_MEMF32(e + 200u), uz = X86_MEMF32(e + 184u);
            if (sh_ok(x) && sh_ok(y) && sh_ok(z)) { float dx = x - S.p0[0], dy = y - S.p0[1], dz = z - S.p0[2]; if (dx * dx + dy * dy + dz * dz > 0.35f * 0.35f) S.gone = 1; }
            if (uz == uz && uz < 0.866f) S.gone = 2;
        }
        return;
    }
    uint32_t h = (e >> 4) & 255u; if (g_so_skip[h] == e && g_so_skipm[h] == model) return;      // known: not one of ours
    char nm[48]; sh_name(base, model, nm); int kind = 0, rule = 0;
    for (int r = 0; r < g_srn && !kind; r++) { if (sh_has(nm, g_sr[r].brk)) { kind = 1; rule = r; } else if (sh_has(nm, g_sr[r].sup)) { kind = 2; rule = r; } }
    if (!kind || g_son >= 128) { g_so_skip[h] = e; g_so_skipm[h] = model; return; }
    float x = X86_MEMF32(e + 192u), y = X86_MEMF32(e + 196u), z = X86_MEMF32(e + 200u); if (!(sh_ok(x) && sh_ok(y) && sh_ok(z))) return;
    SupObj& N = g_so[g_son++]; N.obj = e; N.model = model; N.first = N.last = now; N.kind = (uint8_t)kind; N.rule = (uint8_t)rule; N.gone = 0; N.broke = 0; N.nsup = 0;
    N.p0[0] = x; N.p0[1] = y; N.p0[2] = z; if (!g_so_t0) g_so_t0 = now ? now : 1u;
    if (g_so_log < 40) { g_so_log++; logs("supports: listed "); logs(kind == 1 ? "held " : "support "); logs(nm); logs(" "); logx(e); logs(" at "); gl_logf(x); logs(","); gl_logf(y); logs(","); gl_logf(z); logs("\r\n"); flush_log(); }
}
// v183e: done in the light's own per-frame update sub_00254D50 (vtable +0x28; v183d hooked +0x140 sub_00256210, which never ran for these lights).
// v183d: candle flicker. The game's 'light' effect (class vtable 0x4465C0, 0x190 bytes) parses lightstyle into +0x128 but never uses
// it: nothing flickers. Its per-frame update sub_00256210 sets +0x130 (the strength drawn) = intensity (+0xE4) x level (+0xE0).
// A light whose intensity is exactly 3.98 (turLt_candle) gets that intensity scaled by a fire-like flicker for the update, each
// light on its own phase (from its address), then put back.
X86_EXTERN_FUNC(__imp__sub_00256210);
static int g_fl_log = 0;
static float fl_sin(float x) {      // no libm here: wrap to -pi..pi, then the parabola sine with its correction (error < 0.1 %)
    const float PI = 3.14159265f, TP = 6.28318531f; float q = x / TP; int k = (int)q; if (q < 0.f) k--; x -= (float)k * TP; if (x > PI) x -= TP;
    float y = 1.27323954f * x - 0.40528473f * x * (x < 0.f ? -x : x); return 0.225f * (y * (y < 0.f ? -y : y) - y) + y;
}
static int g_fl_seen = 0;
X86_EXTERN_FUNC(__imp__sub_00254D50);
static uint32_t g_flL[64]; static uint32_t g_flN = 0; static float g_flS[64]; static float g_flC[64][4]; static int g_fl_dbg = 0; static uint32_t g_fl_dbt = 0; static float g_fl_p130 = 0.f, g_fl_p13c = 0.f;
X86_FUNC(sub_00254D50) {
    uint32_t L = ctx.ecx;
    if (gptr(L) && X86_MEM32(L) == 0x4465C0u) {      // a 'light' effect
        float in = X86_MEMF32(L + 0xE4u);
        if (g_fl_seen < 12) { g_fl_seen++; logs("candle flicker: light update "); logx(L); logs(" intensity "); gl_logf(in); logs(" level "); gl_logf(X86_MEMF32(L + 0xE0u)); logs(" size "); gl_logf(X86_MEMF32(L + 0x13Cu)); logs("\r\n"); flush_log(); } bool mine = in > 3.9799f && in < 3.9801f;
        int slot = -1; for (uint32_t i = 0; i < g_flN; i++) if (g_flL[i] == L) { slot = (int)i; break; }
        if (mine && slot < 0) { if (g_flN < 64u) { slot = (int)g_flN; g_flL[g_flN++] = L; } else { g_flL[(L >> 4) & 63u] = L; slot = (int)((L >> 4) & 63u); } g_flS[slot] = 0.f; g_flC[slot][3] = 0.f; }
        if (slot >= 0 && (mine || (in > 1.5f && in < 5.0f))) {      // ours (the intensity stays within the flicker's range while it is ours)
            float t = (float)X86_MEM32(CLOCK) * 0.001f, ph = (float)((L >> 4) & 1023u) * 0.6137f;
            float f = 0.82f + 0.11f * fl_sin(t * 6.3f + ph) + 0.07f * fl_sin(t * 13.7f + 2.1f * ph) + 0.05f * fl_sin(t * 27.1f + 3.7f * ph) + 0.06f * sh_rnd();
            if (f < 0.45f) f = 0.45f;
            X86_MEMF32(L + 0xE4u) = 3.98f * f;      // left flickered: whatever reads it later this frame sees the flicker too
            // v183g: the strength actually drawn is +0x130 (= intensity x level, only set by sub_00256210, which does not run for these
            // lights) and the reach +0x13C (worked out from it once at the start): both are driven here.
            if (slot == 0) { g_fl_p130 = X86_MEMF32(L + 0x130u); g_fl_p13c = X86_MEMF32(L + 0x13Cu); }
            if (!g_flS[slot]) g_flS[slot] = X86_MEMF32(L + 0x13Cu);
            X86_MEMF32(L + 0x130u) = 3.98f * f * X86_MEMF32(L + 0xE0u);
            if (g_flS[slot] > 0.1f && g_flS[slot] < 100.f) X86_MEMF32(L + 0x13Cu) = g_flS[slot] * (0.55f + 0.45f * f);
            // v183h: +0x130 / +0x13C made no visible difference either. The effect holds a light record at +0x120 (style +8, strength
            // +0x10, reach +0x1C, colour as floats +0x20 = effect +0x140, falloff +0x50): the float colour is scaled too, and the
            // first flickered light's values are logged twice a second so the log shows whether the game writes them back.
            if (g_flC[slot][3] == 0.f) { for (int k = 0; k < 3; k++) g_flC[slot][k] = X86_MEMF32(L + 0x140u + 4u * k); g_flC[slot][3] = 1.f; }
            for (int k = 0; k < 3; k++) { float c = g_flC[slot][k]; if (c == c && c > -1.f && c < 300.f) X86_MEMF32(L + 0x140u + 4u * k) = c * f; }
            if (slot == 0 && g_fl_dbg < 10 && X86_MEM32(CLOCK) - g_fl_dbt > 500u) { g_fl_dbt = X86_MEM32(CLOCK); g_fl_dbg++;
                logs("candle flicker: f "); gl_logf(f); logs(" colour was "); gl_logf(g_flC[0][0]); logs(","); gl_logf(g_flC[0][1]); logs(","); gl_logf(g_flC[0][2]);
                logs(" +0x130 before "); gl_logf(g_fl_p130); logs(" +0x13C before "); gl_logf(g_fl_p13c); logs(" flags98 "); logx(X86_MEM32(L + 0x98u)); logs(" typeflags "); logx(X86_MEM32(L + 0x184u)); logs(" slot59 "); logn(X86_MEM8(L + 0x59u)); logs("\r\n"); flush_log(); }
            if (g_fl_log < 3) { g_fl_log++; logs("candle flicker: light "); logx(L); logs(" flickering\r\n"); flush_log(); }
        } else if (slot >= 0) { g_flL[slot] = 0; g_flS[slot] = 0.f; g_flC[slot][3] = 0.f; }      // that memory is another light now
    }
    __imp__sub_00254D50(ctx, base);
}
// v183c: an object's first update (sub_00063AC0, ret) walks the group list at [obj+0x24] without testing it; a stage object made
// without one (the Church's light-beam objects first had a model the game builds no group for) crashed the match load (reading
// guest 0x12). Such an object is left alone instead (logged).
static int g_ac_log = 0;
X86_FUNC(sub_00063AC0) {
    uint32_t o = ctx.ecx;
    if (gptr(o) && X86_MEM8(o + 0x10u) != 3u && !gptr(X86_MEM32(o + 0x24u))) {
        if (g_ac_log < 12) { g_ac_log++; char nm[48]; sh_name(base, sh_model(base, o), nm); logs("objects: "); logx(o); logs(" \""); logs(nm); logs("\" has no group (+0x24): its first update skipped (it would crash)\r\n"); flush_log(); }
        ctx.esp += 4u; return;
    }
    __imp__sub_00063AC0(ctx, base);
}
// v186: THE CANDLE FLICKER, where the lights are really handed to the renderer. Every frame each active light is ADDED to its
// sector's list by sub_00022970(this = sector; matrix*, effect, light record* (96 bytes) or 0, x) ret 0x10: it copies the record
// into a node of the frame's pool (0x4AF560 + 192 x count at 0x4A44A0, at most 100; record at node +0x50, strength at +0x5C / +0x60).
// v185 looked for those nodes at the wrong moment and found none. Here the node just written is changed: a candle light
// (a 'light' effect, vtable 0x4465C0, intensity 2.02) gets its strength x a fire flicker of its own, and 0 when the marker it sits
// on (effect +0x90) was removed because its candelabra broke (g_cd_dead, filled by sup_break) or is going / freed.
X86_EXTERN_FUNC(__imp__sub_00022970);
static uint32_t g_cd_dead[32]; static uint32_t g_cd_deadn = 0; static int g_cf_log = 0, g_cf_offlog = 0;
static void g_cd_dead_add(uint32_t o) { if (g_cd_deadn < 32u) g_cd_dead[g_cd_deadn++] = o; }
static void g_cd_dead_clear() { g_cd_deadn = 0; }
X86_FUNC(sub_00022970) {
    uint32_t eff = X86_MEM32(ctx.esp + 8u), rec = X86_MEM32(ctx.esp + 12u), cnt = X86_MEM32(0x4A44A0u);
    __imp__sub_00022970(ctx, base);
    if (cnt >= 100u || !rec || !gptr(eff) || X86_MEM32(eff) != 0x4465C0u) return;
    float in = X86_MEMF32(eff + 0xE4u); if (!(in > 2.0199f && in < 2.0201f)) return;
    uint32_t nd = 0x4AF560u + 192u * cnt, mk = X86_MEM32(eff + 0x90u);
    bool off = false;
    for (uint32_t i = 0; i < g_cd_deadn && i < 32u; i++) if (g_cd_dead[i] == mk) off = true;
    if (!off && gptr(mk)) { uint32_t fl = X86_MEM32(mk + 0x3Cu); if (fl == 0xDDDDDDDDu || (fl & 0x1000000u)) off = true; }
    if (g_cf_log < 6) { g_cf_log++; logs("candle flicker: light node "); logx(nd); logs(" strength "); gl_logf(X86_MEMF32(nd + 0x5Cu)); logs(" / "); gl_logf(X86_MEMF32(nd + 0x60u)); logs(" radius "); gl_logf(X86_MEMF32(nd + 0x6Cu)); logs(" on marker "); logx(mk); logs("\r\n"); flush_log(); }
    if (off) { X86_MEMF32(nd + 0x5Cu) = 0.f; X86_MEMF32(nd + 0x60u) = 0.f; if (g_cf_offlog < 4) { g_cf_offlog++; logs("candle flicker: a broken candelabra's light kept dark\r\n"); flush_log(); } return; }
    float t = (float)X86_MEM32(0x49E924u) * 0.001f, ph = (float)((eff >> 4) & 1023u) * 0.6137f;
    float f = 0.66f + 0.20f * cdl_sin(t * 5.1f + ph) + 0.13f * cdl_sin(t * 11.3f + 2.1f * ph) + 0.09f * cdl_sin(t * 23.9f + 3.7f * ph) + 0.05f * sh_rnd();
    if (f < 0.2f) f = 0.2f;
    X86_MEMF32(nd + 0x5Cu) *= f; X86_MEMF32(nd + 0x60u) *= f;
}
// ---- v187: FIRE LIGHT STYLES = the game's own LIGHT GROUPS (how the game makes light flicker) ----
// The game keeps 32 light groups at 0x528758 (20 bytes each: on, active, float strength, byte strength, callback). sub_00209750
// runs once a frame and asks each group's callback for its strength; groups 1-3 are the stock flickers (0.95-1, 0.8-1, 0.7-1: weak),
// 4-6 pulses, 7-9 random blinks. A material's "lightstyle N" (shaders add and glow) multiplies what is drawn by group N; level
// light records (+8) and a fighter light set's lights (set +0x94..) name a group the same way. Groups 10-15 were unused: the engine
// drives them as six fire flickers with their own rhythm (0.3-1.0), so a stage material can say "lightstyle 10" .. "lightstyle 15".
X86_EXTERN_FUNC(__imp__sub_00209750);
static int g_ls_log = 0;
X86_FUNC(sub_00209750) {
    __imp__sub_00209750(ctx, base);
    float t = (float)X86_MEM32(0x49E924u) * 0.001f;
    for (uint32_t k = 0; k < 6u; k++) {
        uint32_t g = 0x528758u + 20u * (10u + k); float ph = 1.7f * (float)k, sp = 1.0f + 0.09f * (float)k;
        float f = 0.62f + 0.20f * cdl_sin(t * 9.0f * sp + ph) + 0.15f * cdl_sin(t * 17.3f * sp + 2.1f * ph) + 0.10f * cdl_sin(t * 31.0f + 3.7f * ph) + 0.08f * sh_rnd();      // v187b: deeper and faster
        if (f < 0.22f) f = 0.22f; if (f > 1.0f) f = 1.0f;
        X86_MEM32(g) = 1u; X86_MEM32(g + 4u) = 1u; X86_MEMF32(g + 8u) = f; X86_MEM8(g + 12u) = (uint8_t)(f * 255.0f); X86_MEM32(g + 16u) = 0u;
    }
    if (g_ls_log < 2 && X86_MEM32(0x49E924u) > 0u) { g_ls_log++; logs("fire light styles: groups 10-15 driven, group 10 strength "); gl_logf(X86_MEMF32(0x528758u + 208u)); logs(", stock group 3 strength "); gl_logf(X86_MEMF32(0x528758u + 68u)); logs("\r\n"); flush_log(); }
}
X86_FUNC(sub_00063EB0) { g_gb = base; uint32_t e = ctx.ecx; own(ctx, base, e, __imp__sub_00063EB0); gr_tick(ctx, base, e); laser_tick(ctx, base, e); pym_tick(ctx, base, e); sf_hits(ctx, base, e); cpu_tick(ctx, base, e); cg_tick(ctx, base, e); ck_tick(ctx, base, e); bl_tick(ctx, base, e); sup_tick(ctx, base, e); }
X86_FUNC(sub_000640B0) { g_gb = base; own(ctx, base, ctx.ecx, __imp__sub_000640B0); }

// The clock's update (GameCube z_time on fn_801AF790): its time scale (+0x58, easing toward +0x60) times `now` for the frame; `now`
// eases toward the slowest live Bullet Time's world speed at 4 a second of real time (+0x30).
static uint32_t g_frame = 0;   // counts clock updates
X86_FUNC(sub_00278050) { g_gb = base;
    g_frame++;
    uint32_t c = ctx.ecx;
    float target = 1.f;
    if (g_zn) for (int i = 0; i < 2; i++) { ZSlot* s = z_live(ctx, base, g_slot[i].actor, 64); if (s && g_z[s->entry].slow < target) target = g_z[s->entry].slow; }
    flip_tick(base, c);
    if (target == 1.f && g_now == 1.f) { __imp__sub_00278050(ctx, base); return; }
    float step = 4.f * X86_MEMF32(c + 0x30u), d = target - g_now;
    g_now = d > step ? g_now + step : d < -step ? g_now - step : target;
    if (g_now < 0.05f) g_now = 0.05f;
    float s58 = X86_MEMF32(c + 0x58u), s60 = X86_MEMF32(c + 0x60u);
    X86_MEMF32(c + 0x58u) = s58 * g_now; X86_MEMF32(c + 0x60u) = s60 * g_now;
    __imp__sub_00278050(ctx, base);
    X86_MEMF32(c + 0x58u) = X86_MEMF32(c + 0x58u) / g_now; X86_MEMF32(c + 0x60u) = s60;
}
// A state timer's rate for the 6 inlined setters (effect_overrides.cpp): 1 / now for an actor in Bullet Time.
extern "C" double z_rate_mul(uint8_t* base, uint32_t actor) {
    if (g_now == 1.f || !g_zn) return 1.0;
    for (int i = 0; i < 2; i++) if (g_slot[i].actor == actor && (g_z[g_slot[i].entry].flags & 64) && X86_MEM32(CLOCK) - g_slot[i].stamp < 250u) return 1.0 / g_now;
    return 1.0;
}
// Each live Bullet Time actor's rigid body ([actor+0x198], motion [rb+0x50], linear velocity +0xD0) times k, plus g on its z while
// Havok's gravity pulls it ([actor+0x1A4] = 0) (GameCube hasten).
static void hasten(X86Context& ctx, uint8_t* base, float k, float g) {
    for (int i = 0; i < 2; i++) {
        ZSlot* s = z_live(ctx, base, g_slot[i].actor, 64);
        if (!s) continue;
        uint32_t rb = X86_MEM32(s->actor + 0x198u), m = rb ? X86_MEM32(rb + 0x50u) : 0;
        if (!m) continue;
        X86_MEMF32(m + 0xD0u) *= k; X86_MEMF32(m + 0xD4u) *= k;
        X86_MEMF32(m + 0xD8u) = X86_MEMF32(m + 0xD8u) * k + (X86_MEM32(s->actor + 0x1A4u) ? 0.f : g);
    }
}
// The Havok step (GameCube z_step on fn_80061A10): Bullet Time bodies move 1 / now as fast.
static void rp_step(uint8_t* base);
// v48: Havok steps at most 1/20 s, so a stall isn't resolved as one big push
static const float STEP_MAX = 0.05f;
X86_FUNC(sub_002CEC40) { g_gb = base;
    rp_step(base);      // v124: the ring ropes
    if (X86_MEMF32(ctx.esp + 4u) > STEP_MAX) X86_MEMF32(ctx.esp + 4u) = STEP_MAX;
    if (g_now == 1.f || !g_zn) { __imp__sub_002CEC40(ctx, base); return; }
    float secs = X86_MEMF32(ctx.esp + 4u), fast = 1.f / g_now;
    hasten(ctx, base, fast, 0.f);
    __imp__sub_002CEC40(ctx, base);
    hasten(ctx, base, g_now, (fast - g_now) * secs * -20.f);
}

// The damage taken from hit type t (1 - tuning field 134 + t), scaled like type 0's to the Z value while Z changes it.
X86_FUNC(sub_00030BC0) { g_gb = base;
    uint32_t actor = ctx.ecx;
    ZSlot* s = g_zn ? z_live(ctx, base, actor, 16) : 0;
    __imp__sub_00030BC0(ctx, base);
    if (!s || g_z[s->entry].taken < 0.f) return;
    uint32_t t = X86_MEM32(actor + 0x184u);
    if (!t) return;
    uint32_t arr = X86_MEM32(t + 0x24u), var = X86_MEM32(actor + 0x188u);
    float zero = 1.f - X86_MEMF32(X86_MEM32(arr + (134u * 9u + var) * 4u + 8u));
    double v = g_z[s->entry].taken;
    if (zero > 0.f) v = v * X87_ST(0) / zero;
    X87_ST(0) = v;
}


// ---- the gun (z_button.gun; GameCube gun.s), v24: drawing and holstering ----
// mods\characters\gun.bin (ImperfectLab): u32 count, then entries of 0x120 bytes as main.dol's gun table (little-endian):
// u8 gun bone, hand, holster anchor, nodes a model needs, flags (1 machine gun), upper arm, forearm, swap bone or 0xff; f32 energy
// per shot @8; gun bone's bind position[3] @0xC; holster K[4][3] @0x18 (gun skin matrix = K times the anchor's); arm bind
// positions @0x48; draw progress per ms @0x6C; bone masks @0x70; entity name @0xA0, alt @0xC0; swap K @0xE0; swap bind @0x110.
// The model (as GameCube): skin matrices at [model+0x64], 64 bytes per node (rows of 16, translation at +0x30), node count
// [[model]+9]; bone positions at [model+0xB0] (GameCube +0xA8), 16 bytes per node. The pose is sub_0020F7D0 (fn_8019D5E0),
// called from the model draw sub_0020A210 (fn_801A479C) with the actor's world matrix (actor + 0x90).
static uint8_t g_gun[MAX_NEW][0x120]; static int g_gunn = 0;
struct GunState { uint32_t actor, last; int entry; float progress; uint32_t attack, shot, ctrl, ready, reload_due, reload_end, gren_thrown; };
static GunState g_gs[4]; static int g_gs_next = 0;
static uint32_t g_draw_actor = 0;
static int g_gun_logged = 0;
static void burst_read(int e);
static void prop_read(int e);
static void gun_init() {
    char p[700]; path(p, "mods\\characters\\gun.bin");
    void* h = CreateFileA(p, 0x80000000u, 1, 0, 3, 0x80, 0);
    if (h == (void*)~(uintptr_t)0) return;
    static uint8_t buf[4 + MAX_NEW * 0x120]; uint32_t got = 0;
    ReadFile(h, buf, sizeof(buf), &got, 0); CloseHandle(h);
    if (got < 4) return;
    uint32_t n = (uint32_t)buf[0] | ((uint32_t)buf[1] << 8) | ((uint32_t)buf[2] << 16) | ((uint32_t)buf[3] << 24);
    for (uint32_t i = 0; i < n && i < MAX_NEW && 4u + 0x120u * (i + 1) <= got; i++) {
        for (int k = 0; k < 0x120; k++) g_gun[i][k] = buf[4 + 0x120 * i + k];
        g_gunn++;
        logs("gun: "); logs((const char*)&g_gun[i][0xA0]); logs(" bone "); logn(g_gun[i][0]); logs(" hand "); logn(g_gun[i][1]);
        logs(" anchor "); logn(g_gun[i][2]); logs(g_gun[i][7] != 0xff ? " with a swap\r\n" : "\r\n");
        burst_read((int)i); prop_read((int)i);
    }
}
static float gf(int e, int o) { float v; uint8_t* p = &g_gun[e][o]; __builtin_memcpy(&v, p, 4); return v; }
// v143: a burst gun (mods\characters\<internal>.burst, one line: "pellets 7 spread 12 cooldown 5"): each shot fires that many
// bullets at once, fanned out up to spread degrees either side, and the gun can't shoot again for cooldown seconds.
struct GunBurst { int pellets; float spread, cooldown, reload; int superthrow, grenade, cutscene; };
static GunBurst g_burst[MAX_NEW];
static float s_num(const char* t) {
    float v = 0.f, f = 0.f, d = 1.f; int neg = 0;
    if (*t == '-') { neg = 1; t++; }
    for (; *t >= '0' && *t <= '9'; t++) v = v * 10.f + (float)(*t - '0');
    if (*t == '.') for (t++; *t >= '0' && *t <= '9'; t++) { d *= 10.f; f = f * 10.f + (float)(*t - '0'); }
    v += f / d; return neg ? -v : v;
}
static void burst_read(int e) {
    GunBurst& b = g_burst[e]; b.pellets = 0; b.spread = 0.f; b.cooldown = 0.f; b.reload = 0.f; b.superthrow = 0; b.grenade = 0; b.cutscene = 0;
    const char* nm = (const char*)&g_gun[e][0xA0]; if (nm[0] == 'p' && nm[1] == 'l' && nm[2] == 'r' && nm[3] == '_') nm += 4;
    char rel[160] = "mods\\characters\\", p[700]; uint32_t q = slen(rel);
    for (uint32_t i = 0; nm[i] && q < 150; i++) rel[q++] = nm[i];
    const char* ext = ".burst"; for (uint32_t i = 0; ext[i]; i++) rel[q++] = ext[i]; rel[q] = 0;
    path(p, rel);
    static uint8_t buf[512]; uint32_t n = read_file(p, buf, sizeof(buf) - 1); if (n == ~0u) return;
    buf[n] = 0;
    char w[32]; const char* t = (const char*)buf; const char* key = 0;
    while (*t) {
        while (*t == ' ' || *t == '\t' || *t == '\r' || *t == '\n' || *t == ',') t++;
        if (!*t) break;
        uint32_t k = 0; while (*t && *t != ' ' && *t != '\t' && *t != '\r' && *t != '\n' && *t != ',' && k < 31) w[k++] = *t++; w[k] = 0;
        if (key) {
            float v = s_num(w);
            if (s_ieq(key, "pellets")) b.pellets = (int)v; else if (s_ieq(key, "spread")) b.spread = v; else if (s_ieq(key, "cooldown")) b.cooldown = v; else if (s_ieq(key, "reload")) b.reload = v; else if (s_ieq(key, "superthrow")) b.superthrow = (int)v; else if (s_ieq(key, "grenade")) b.grenade = (int)v; else if (s_ieq(key, "cutscene")) b.cutscene = (int)v;
            key = 0;
        } else {
            static char kb[32]; scpy(kb, w, 32); key = kb;
        }
    }
    if (b.pellets < 1) b.pellets = 1; if (b.pellets > 16) b.pellets = 16;
    if (b.spread < 0.f) b.spread = 0.f; if (b.spread > 45.f) b.spread = 45.f;
    if (b.cooldown < 0.f) b.cooldown = 0.f; if (b.cooldown > 60.f) b.cooldown = 60.f;
    if (b.reload < 0.f) b.reload = 0.f; if (b.reload > 30.f) b.reload = 30.f;
    logs("gun: "); logs(nm); logs(" fires bursts of "); logn((uint32_t)b.pellets); logs(", cooldown ms "); logn((uint32_t)(b.cooldown * 1000.f)); logs(", reload ms "); logn((uint32_t)(b.reload * 1000.f)); if (b.superthrow) logs(", the super throw shoots it"); if (b.grenade > 0) { logs(", grenade on bone "); logn((uint32_t)b.grenade); } if (b.cutscene) logs(", in the hand in cutscenes"); logs("\r\n");
}
static int reloading(uint8_t* base, GunState* s) {
    return s && (s->reload_due || (s->reload_end && (int32_t)(X86_MEM32(CLOCK) - s->reload_end) < 0));
}
// v148: the super throw's own gun (mods\\characters\\<internal>.gunprop, from ImperfectLab): "aim" its barrel and top at bind and
// the hand's bind place; "holster" the thigh bone, the bind-space turn (3 rows) and offset that put it in the thigh holster
struct GunProp { int ok; float b[3], u[3], hand[3]; int thigh; float H[12]; int handbone; int bone; float bind[3]; int also[4]; int nalso; int ah_mo[4], ah_hand[4]; float ah_H[4][12]; int nah; };   // v173 alsohand
static GunProp g_prop[MAX_NEW]; static int g_prop_held[MAX_NEW];   // v163: the super throw's own gun is in the hand this frame
static void prop_read(int e) {
    GunProp& q = g_prop[e]; q.ok = 0; q.handbone = -1; q.bone = 39; q.bind[0] = 0.644f; q.bind[1] = -0.022f; q.bind[2] = 1.643f; q.nalso = 0; q.nah = 0;
    const char* nm = (const char*)&g_gun[e][0xA0]; if (nm[0] == 'p' && nm[1] == 'l' && nm[2] == 'r' && nm[3] == '_') nm += 4;
    char rel[160] = "mods\\characters\\", p[700]; uint32_t k = slen(rel);
    for (uint32_t i = 0; nm[i] && k < 148; i++) rel[k++] = nm[i];
    const char* ext = ".gunprop"; for (uint32_t i = 0; ext[i]; i++) rel[k++] = ext[i]; rel[k] = 0;
    path(p, rel);
    static uint8_t buf[1024]; uint32_t n = read_file(p, buf, sizeof(buf) - 1); if (n == ~0u) return;
    buf[n] = 0;
    static float v[128]; int nv = 0, aim = -1, hol = -1, hnd = -1, bn = -1, alsoAt[4] = { -1, -1, -1, -1 }, nalso = 0, ahAt[4] = { -1, -1, -1, -1 }, nah = 0; char w[40]; const char* t = (const char*)buf;   // v173: 128 (alsohand lines)
    while (*t && nv < 128) {
        while (*t == ' ' || *t == '\t' || *t == '\r' || *t == '\n') t++;
        if (!*t) break;
        uint32_t j = 0; while (*t && *t != ' ' && *t != '\t' && *t != '\r' && *t != '\n' && j < 39) w[j++] = *t++; w[j] = 0;
        if (s_ieq(w, "aim")) aim = nv; else if (s_ieq(w, "holster")) hol = nv; else if (s_ieq(w, "hand")) hnd = nv; else if (s_ieq(w, "bone")) bn = nv; else if (s_ieq(w, "alsohand")) { if (nah < 4) ahAt[nah++] = nv; } else if (s_ieq(w, "also")) { if (nv < 128) alsoAt[nalso < 4 ? nalso++ : 3] = nv; } else if (s_ieq(w, "window")) break; else v[nv++] = s_num(w);
    }
    if (aim < 0 || hol < 0 || aim + 9 > nv || hol + 13 > nv) { logs("gun: "); logs(rel); logs(" is not complete\r\n"); return; }
    for (int i = 0; i < 3; i++) { q.b[i] = v[aim + i]; q.u[i] = v[aim + 3 + i]; q.hand[i] = v[aim + 6 + i]; }
    q.thigh = (int)v[hol];
    if (hnd >= 0 && hnd < nv) q.handbone = (int)v[hnd];
    if (bn >= 0 && bn + 4 <= nv && v[bn] > 0.f && v[bn] < 255.f) { q.bone = (int)v[bn]; for (int i = 0; i < 3; i++) q.bind[i] = v[bn + 1 + i]; }   // v154
    for (int i = 0; i < nalso; i++) if (alsoAt[i] >= 0 && alsoAt[i] < nv) q.also[q.nalso++] = (int)v[alsoAt[i]];   // v155
    for (int i = 0; i < 12; i++) q.H[i] = v[hol + 1 + i];
    for (int i = 0; i < nah; i++) if (ahAt[i] >= 0 && ahAt[i] + 14 <= nv) {   // v173: "alsohand <motion> <hand bone> <12>": that move holds the gun in that hand, H (bind space) first
        int k2 = q.nah++; q.ah_mo[k2] = (int)v[ahAt[i]]; q.ah_hand[k2] = (int)v[ahAt[i] + 1]; for (int c = 0; c < 12; c++) q.ah_H[k2][c] = v[ahAt[i] + 2 + c];
        logs("gun: "); logs(nm); logs(" holds its super throw gun in bone "); logn((uint32_t)q.ah_hand[k2]); logs(" for motion "); logn((uint32_t)q.ah_mo[k2]); logs("\r\n");
    }
    q.ok = 1; logs("gun: "); logs(nm); logs(" has its super throw gun, holstered on bone "); logn((uint32_t)q.thigh); if (q.handbone >= 0) { logs(", held in bone "); logn((uint32_t)q.handbone); } logs(", the gun on bone "); logn((uint32_t)q.bone); logs("\r\n");
}
// v152: extra props (mods\\characters\\<internal>.props): lines "prop <bone> <hand bone> <motion id> <anchor bone> <bind x y z>
// <holster: 3 rows and offset, bind space>": during the motion the prop bone takes the hand's skin matrix, otherwise the holster then
// the anchor's skin matrix (the bat on the back, in the hand for the super stomp)
struct ExtraProp { int bone, hand, motion, anchor; float bind[3], H[12]; };
static ExtraProp g_xprop[MAX_NEW][32]; static int g_xpropn[MAX_NEW];   // v170: 32 lines (v162 16, was 8)
struct PropStrap { int bone, low; float top[3], bot[3]; };   // v155
struct PropGrip { int bone, motion; float H[12]; };   // v171: .props "grip <bone> <motion> <12>": that move holds the prop differently in the hand
static PropGrip g_grip[MAX_NEW][32]; static int g_gripn[MAX_NEW];
static PropStrap g_strap[MAX_NEW][4]; static int g_strapn[MAX_NEW]; static int g_xprop_logged = 0;
static int g_nowallup[MAX_NEW];   // v156: .props "nowallup"
static float g_walldive[MAX_NEW];   // v164: .props "walldive <m>"
static float g_throwangle[MAX_NEW];   // v167: .props "throwshotangle <degrees>"
static int g_fuse[MAX_NEW]; static char g_pierce[MAX_NEW][4][32]; static int g_piercen[MAX_NEW]; static float g_throwshot[MAX_NEW];   // v161: .props "throwshot <health>"   // v159: .props "fuse <ms>", "pierce <projectile template>"
// v192: read for every roster character (e = its roster entry), not only gun.bin's; a gun entry finds its own through g_gun_px
static int g_props_any = 0, g_pierce_any = 0; static int g_gun_px[MAX_NEW];
struct PullArm { int bone, hand, motions, stay; };   // v198: .props "pull <forearm bone> <hand index> <motions> <bone not in the hand, or -1>"
static PullArm g_pull[MAX_NEW]; static int g_pull_any = 0;
static void props_read(int e) {
    g_xpropn[e] = 0; g_strapn[e] = 0; g_gripn[e] = 0; g_nowallup[e] = 0; g_walldive[e] = 0.f; g_throwangle[e] = 0.f; g_fuse[e] = 0; g_piercen[e] = 0; g_throwshot[e] = 0.f; g_pull[e].bone = 0;
    int want = 0;   // v159: 1 = the next word is the fuse in ms, 2 = the next word is the pierce projectile
    const char* nm = g_e[e].internal;
    char rel[160] = "mods\\characters\\", p[700]; uint32_t k = slen(rel);
    for (uint32_t i = 0; nm[i] && k < 148; i++) rel[k++] = nm[i];
    const char* ext = ".props"; for (uint32_t i = 0; ext[i]; i++) rel[k++] = ext[i]; rel[k] = 0;
    path(p, rel);
    static uint8_t buf[8192]; uint32_t n = read_file(p, buf, sizeof(buf) - 1); if (n == ~0u) return;   // v170: 8 KB (v162 4 KB, was 2)
    g_props_any = 1;
    buf[n] = 0;
    static float v[800]; int nv = 0, start[32], np = 0, sst[4] = { -1, -1, -1, -1 }, ns = 0, gst[32], ng = 0, pst = -1; char w[40]; const char* t = (const char*)buf;
    while (*t && nv < 800) {
        while (*t == ' ' || *t == '\t' || *t == '\r' || *t == '\n') t++;
        if (!*t) break;
        uint32_t j = 0; while (*t && *t != ' ' && *t != '\t' && *t != '\r' && *t != '\n' && j < 39) w[j++] = *t++; w[j] = 0;
        if (want == 1) { g_fuse[e] = (int)s_num(w); want = 0; logs("props: "); logs(nm); logs(" grenades go off after "); logn((uint32_t)g_fuse[e]); logs(" ms\r\n"); continue; }
        if (want == 2) {   // v195: up to 4 (an ImperfectLab shot's two costumes)
            want = 0; if (g_piercen[e] >= 4) continue;
            char* d = g_pierce[e][g_piercen[e]++]; uint32_t j2 = 0; for (; w[j2] && j2 < 31; j2++) d[j2] = w[j2]; d[j2] = 0; g_pierce_any = 1;
            logs("props: "); logs(nm); logs(" "); logs(d); logs(" hits go to health\r\n"); continue;
        }
        if (want == 3) { g_throwshot[e] = s_num(w); want = 0; logs("props: "); logs(nm); logs(" super throw shot takes "); gl_logf(g_throwshot[e]); logs(" health\r\n"); continue; }
        if (want == 4) { g_walldive[e] = s_num(w); want = 0; logs("props: "); logs(nm); logs(" power wall attack homes only within "); gl_logf(g_walldive[e]); logs(" m, else drops down\r\n"); continue; }   // v164
        if (s_ieq(w, "walldive")) { want = 4; continue; }
        if (want == 5) { g_throwangle[e] = s_num(w); want = 0; logs("props: "); logs(nm); logs(" super throw shot goes up at "); gl_logf(g_throwangle[e]); logs(" degrees\r\n"); continue; }   // v167
        if (s_ieq(w, "throwshotangle")) { want = 5; continue; }
        if (s_ieq(w, "throwshot")) { want = 3; continue; }
        if (s_ieq(w, "fuse")) { want = 1; continue; }
        if (s_ieq(w, "pierce")) { want = 2; continue; }
        if (s_ieq(w, "prop")) { if (np < 32) start[np++] = nv; } else if (s_ieq(w, "strap")) { if (ns < 4) sst[ns++] = nv; }
        else if (s_ieq(w, "grip")) { if (ng < 32) gst[ng++] = nv; }   // v171
        else if (s_ieq(w, "pull")) pst = nv;   // v198
        else if (s_ieq(w, "nowallup")) { g_nowallup[e] = 1; logs("props: "); logs(nm); logs(" runs along walls but not up them\r\n"); }   // v156
        else v[nv++] = s_num(w);
    }
    for (int i = 0; i < np; i++) {
        if (start[i] + 19 > nv) { logs("props: "); logs(rel); logs(" has a short line\r\n"); break; }
        ExtraProp& x = g_xprop[e][g_xpropn[e]];
        const float* q = &v[start[i]];
        x.bone = (int)q[0]; x.hand = (int)q[1]; x.motion = (int)q[2]; x.anchor = (int)q[3];
        for (int c = 0; c < 3; c++) x.bind[c] = q[4 + c];
        for (int c = 0; c < 12; c++) x.H[c] = q[7 + c];
        g_xpropn[e]++;
        logs("props: "); logs(nm); logs(" bone "); logn((uint32_t)x.bone); logs(" in bone "); logn((uint32_t)x.hand); logs(" for motion "); logn((uint32_t)x.motion);
        logs(", else on bone "); logn((uint32_t)x.anchor); logs("\r\n");
    }
    for (int i = 0; i < ng; i++) {   // v171 grips
        if (gst[i] + 14 > nv) { logs("props: "); logs(rel); logs(" has a short grip line\r\n"); break; }
        PropGrip& q = g_grip[e][g_gripn[e]++]; const float* a = &v[gst[i]];
        q.bone = (int)a[0]; q.motion = (int)a[1]; for (int c = 0; c < 12; c++) q.H[c] = a[2 + c];
        logs("props: "); logs(nm); logs(" bone "); logn((uint32_t)q.bone); logs(" has its own grip for motion "); logn((uint32_t)q.motion); logs("\r\n");
    }
    if (pst >= 0 && pst + 4 > nv) { logs("props: "); logs(rel); logs(" has a short pull line\r\n"); }
    else if (pst >= 0) {   // v198
        PullArm& q = g_pull[e]; q.bone = (int)v[pst]; q.hand = (int)v[pst + 1]; q.motions = (int)v[pst + 2]; q.stay = (int)v[pst + 3]; g_pull_any = 1;
        logs("props: "); logs(nm); logs(" ranged pickup sends bone "); logn((uint32_t)q.bone); logs(" to the object");
        if (q.stay >= 0) { logs(", without bone "); logn((uint32_t)q.stay); }
        logs("\r\n");
    }
    for (int i = 0; i < ns; i++) {   // v155 straps
        if (sst[i] + 8 > nv) { logs("props: "); logs(rel); logs(" has a short strap line\r\n"); break; }
        PropStrap& q = g_strap[e][g_strapn[e]++]; const float* a = &v[sst[i]];
        q.bone = (int)a[0]; q.low = (int)a[1]; for (int c = 0; c < 3; c++) { q.top[c] = a[2 + c]; q.bot[c] = a[5 + c]; }
        logs("props: "); logs(nm); logs(" bone "); logn((uint32_t)q.bone); logs(" strapped: its bottom follows bone "); logn((uint32_t)q.low); logs("\r\n");
    }
}
// v194: <internal>.grenade "bone <n>", "fuse <ms>", up to 8 "throw <motion> <ms>": the bone shows only in those motions until ms in
struct Grenade { int bone, n; uint32_t motion[8], ms[8]; };
static Grenade g_gren[MAX_NEW]; static int g_gren_any = 0;
static void grenade_read(int e) {
    Grenade& g = g_gren[e]; g.bone = 0; g.n = 0;
    const char* nm = g_e[e].internal;
    char rel[160] = "mods\\characters\\", p[700]; uint32_t k = slen(rel);
    for (uint32_t i = 0; nm[i] && k < 148; i++) rel[k++] = nm[i];
    const char* ext = ".grenade"; for (uint32_t i = 0; ext[i]; i++) rel[k++] = ext[i]; rel[k] = 0;
    path(p, rel);
    static uint8_t buf[1024]; uint32_t n = read_file(p, buf, sizeof(buf) - 1); if (n == ~0u) return;
    buf[n] = 0;
    float v[2]; int nv = 0, want = 0; char w[40]; const char* t = (const char*)buf;   // want: 1 bone, 2 fuse, 3 throw
    while (*t) {
        while (*t == ' ' || *t == '\t' || *t == '\r' || *t == '\n') t++;
        if (!*t) break;
        uint32_t j = 0; while (*t && *t != ' ' && *t != '\t' && *t != '\r' && *t != '\n' && j < 39) w[j++] = *t++; w[j] = 0;
        if (s_ieq(w, "bone")) { want = 1; nv = 0; continue; }
        if (s_ieq(w, "fuse")) { want = 2; nv = 0; continue; }
        if (s_ieq(w, "throw")) { want = 3; nv = 0; continue; }
        if (!want) continue;
        v[nv++] = s_num(w);
        if (want == 1) { g.bone = (int)v[0]; want = 0; }
        else if (want == 2) { g_fuse[e] = (int)v[0]; want = 0; }
        else if (nv == 2) { if (g.n < 8) { g.motion[g.n] = (uint32_t)v[0]; g.ms[g.n] = (uint32_t)v[1]; g.n++; } want = 0; }
    }
    if (g.bone <= 0) { logs("grenade: "); logs(rel); logs(" names no bone\r\n"); return; }
    g_gren_any = 1;
    logs("grenade: "); logs(nm); logs(" on bone "); logn((uint32_t)g.bone); logs(", fuse ms "); logn((uint32_t)g_fuse[e]); logs(", thrown by "); logn((uint32_t)g.n); logs(" moves\r\n");
}
struct GrenSlot { uint32_t actor, motion, start; float t; };
static GrenSlot g_grs[8]; static int g_grs_next = 0;
static void grenade_pose(uint8_t* base, int e, uint32_t actor, uint32_t data, uint32_t mats, uint32_t pos) {
    if (e < 0 || g_gren[e].bone <= 0) return;
    const Grenade& g = g_gren[e];
    if ((uint32_t)g.bone >= (uint32_t)X86_MEM8(data + 9u)) return;
    uint32_t an = anim_of(base, actor), mo = gptr(an) && X86_MEM32(an + 0x48u) ? X86_MEM32(an + 0x44u) : 0xFFFFFFFFu, now = X86_MEM32(CLOCK);
    float t = mo != 0xFFFFFFFFu ? X86_MEMF32(an + 0x30u) : 0.f;   // v194c: the motion's own time, which goes back when it restarts
    GrenSlot* s = 0;
    for (int i = 0; i < 8; i++) if (g_grs[i].actor == actor) s = &g_grs[i];
    if (!s) { s = &g_grs[g_grs_next++ & 7]; s->actor = actor; s->motion = ~mo; }
    if (s->motion != mo || t < s->t) { s->motion = mo; s->start = now; }
    s->t = t;
    for (int i = 0; i < g.n; i++) if (g.motion[i] == mo && now - s->start < g.ms[i]) return;   // in the hand until the throw
    uint32_t m = mats + 64u * (uint32_t)g.bone, at = pos + 16u * (uint32_t)g.bone;
    for (uint32_t r = 0; r < 3; r++) for (uint32_t c = 0; c < 3; c++) X86_MEMF32(m + 16u * r + 4u * c) = 0.f;
    for (uint32_t c = 0; c < 3; c++) X86_MEMF32(m + 0x30u + 4u * c) = X86_MEMF32(at + 4u * c);
}
static void props_init(int count) {
    for (int g = 0; g < MAX_NEW; g++) g_gun_px[g] = -1;
    for (int r = 0; r < count; r++) { props_read(r); grenade_read(r); }
    for (int g = 0; g < g_gunn; g++) {
        const char* in = (const char*)&g_gun[g][0xA0]; if (in[0] == 'p' && in[1] == 'l' && in[2] == 'r' && in[3] == '_') in += 4;
        for (int r = 0; r < count; r++) if (ieq(in, g_e[r].internal)) { g_gun_px[g] = r; break; }
    }
}
// the roster entry of an actor by its entity name ("plr_<internal>" / "plr_alt<Internal>"), or -1; a found one is cached and rechecked
static int props_match(const char* t) {
    char a[40], b[40];
    for (int r = 0; r < g_count; r++) {
        put_name((uint8_t*)a, "plr_", g_e[r].internal, 0); a[31] = 0;
        put_name((uint8_t*)b, "plr_alt", g_e[r].internal, 1); b[31] = 0;
        if (ieq(t, a) || ieq(t, b)) return r;
    }
    return -1;
}
static uint32_t g_pn_actor[4], g_pn_off[4]; static int g_pn_entry[4], g_pn_next = 0;
static int props_entry(uint8_t* base, uint32_t actor) {
    char t[40];
    for (int i = 0; i < 4; i++) if (g_pn_actor[i] == actor) {
        for (int n = 0; n < 32; n++) t[n] = (char)X86_MEM8(actor + g_pn_off[i] + (uint32_t)n); t[31] = 0;
        if (props_match(t) == g_pn_entry[i]) return g_pn_entry[i];
        g_pn_actor[i] = 0;
    }
    for (uint32_t o = 0; o < 0x800u; o += 4) {
        if (X86_MEM8(actor + o) != 'p' || X86_MEM8(actor + o + 1) != 'l' || X86_MEM8(actor + o + 2) != 'r' || X86_MEM8(actor + o + 3) != '_') continue;
        for (int n = 0; n < 32; n++) t[n] = (char)X86_MEM8(actor + o + (uint32_t)n); t[31] = 0;
        int r = props_match(t);
        if (r >= 0) { int i = g_pn_next++ & 3; g_pn_actor[i] = actor; g_pn_off[i] = o; g_pn_entry[i] = r; }
        return r;
    }
    return -1;
}
static void props_pose(uint8_t* base, int e, uint32_t actor, uint32_t data, uint32_t mats, uint32_t pos) {
    if (e < 0 || !g_xpropn[e]) return;
    uint32_t an = anim_of(base, actor), mo = gptr(an) && X86_MEM32(an + 0x48u) ? X86_MEM32(an + 0x44u) : 0xFFFFFFFFu;
    uint32_t nb = (uint32_t)X86_MEM8(data + 9u);
    for (int i = 0; i < g_xpropn[e]; i++) {
        // v153: a bone's first line places it; a later line for the same bone only names another move it is held in
        int first = 1;
        for (int k = 0; k < i; k++) if (g_xprop[e][k].bone == g_xprop[e][i].bone) first = 0;
        if (!first) continue;
        ExtraProp x = g_xprop[e][i];
        for (int k = i; k < g_xpropn[e]; k++) if (g_xprop[e][k].bone == x.bone && mo == (uint32_t)g_xprop[e][k].motion) { x.motion = g_xprop[e][k].motion; x.hand = g_xprop[e][k].hand; break; }
        if ((uint32_t)x.bone >= nb || (uint32_t)x.hand >= nb || (uint32_t)x.anchor >= nb) continue;
        uint32_t m = mats + 64u * (uint32_t)x.bone, at = pos + 16u * (uint32_t)x.bone;
        float M[3][3], T[3];
        if (mo == (uint32_t)x.motion) {
            uint32_t hm = mats + 64u * (uint32_t)x.hand;
            for (int a = 0; a < 3; a++) { for (int b = 0; b < 3; b++) M[a][b] = X86_MEMF32(hm + 16u * a + 4u * b); T[a] = X86_MEMF32(hm + 0x30u + 4u * a); }
            for (int gi = 0; gi < g_gripn[e]; gi++) {   // v171: this move's own grip: H (rows) before the hand, as a holster's H before its anchor
                const PropGrip& q = g_grip[e][gi]; if (q.bone != x.bone || (uint32_t)q.motion != mo) continue;
                float Hm[3][3], Ht[3]; for (int a = 0; a < 3; a++) { for (int b = 0; b < 3; b++) Hm[a][b] = M[a][b]; Ht[a] = T[a]; }
                for (int a = 0; a < 3; a++) for (int b = 0; b < 3; b++) M[a][b] = q.H[3 * a] * Hm[0][b] + q.H[3 * a + 1] * Hm[1][b] + q.H[3 * a + 2] * Hm[2][b];
                for (int b = 0; b < 3; b++) T[b] = q.H[9] * Hm[0][b] + q.H[10] * Hm[1][b] + q.H[11] * Hm[2][b] + Ht[b];
                break;
            }
            if (!g_xprop_logged) { g_xprop_logged = 1; logs("props: in the hand for its move\r\n"); flush_log(); }
        } else {
            uint32_t tm = mats + 64u * (uint32_t)x.anchor;
            float Tm[3][3], Tt[3];
            for (int a = 0; a < 3; a++) { for (int b = 0; b < 3; b++) Tm[a][b] = X86_MEMF32(tm + 16u * a + 4u * b); Tt[a] = X86_MEMF32(tm + 0x30u + 4u * a); }
            for (int a = 0; a < 3; a++) for (int b = 0; b < 3; b++) M[a][b] = x.H[3 * a] * Tm[0][b] + x.H[3 * a + 1] * Tm[1][b] + x.H[3 * a + 2] * Tm[2][b];
            for (int b = 0; b < 3; b++) T[b] = x.H[9] * Tm[0][b] + x.H[10] * Tm[1][b] + x.H[11] * Tm[2][b] + Tt[b];
            // v155: strapped: the top stays where the anchor puts it, the bottom swings to where the low bone would put it
            for (int si = 0; si < g_strapn[e]; si++) {
                const PropStrap& q = g_strap[e][si];
                if (q.bone != x.bone || (uint32_t)q.low >= nb) continue;
                uint32_t lm = mats + 64u * (uint32_t)q.low;
                float Lm[3][3], Lt[3], ML[3][3], TL[3];
                for (int a = 0; a < 3; a++) { for (int b = 0; b < 3; b++) Lm[a][b] = X86_MEMF32(lm + 16u * a + 4u * b); Lt[a] = X86_MEMF32(lm + 0x30u + 4u * a); }
                for (int a = 0; a < 3; a++) for (int b = 0; b < 3; b++) ML[a][b] = x.H[3 * a] * Lm[0][b] + x.H[3 * a + 1] * Lm[1][b] + x.H[3 * a + 2] * Lm[2][b];
                for (int b = 0; b < 3; b++) TL[b] = x.H[9] * Lm[0][b] + x.H[10] * Lm[1][b] + x.H[11] * Lm[2][b] + Lt[b];
                float A[3], Bn[3], Bw[3], u[3], w[3];
                for (int b = 0; b < 3; b++) {
                    A[b] = q.top[0] * M[0][b] + q.top[1] * M[1][b] + q.top[2] * M[2][b] + T[b];
                    Bn[b] = q.bot[0] * M[0][b] + q.bot[1] * M[1][b] + q.bot[2] * M[2][b] + T[b];
                    Bw[b] = q.bot[0] * ML[0][b] + q.bot[1] * ML[1][b] + q.bot[2] * ML[2][b] + TL[b];
                    u[b] = Bn[b] - A[b]; w[b] = Bw[b] - A[b];
                }
                float lu = __builtin_sqrtf(u[0] * u[0] + u[1] * u[1] + u[2] * u[2]), lw = __builtin_sqrtf(w[0] * w[0] + w[1] * w[1] + w[2] * w[2]);
                if (lu < 1e-5f || lw < 1e-5f) continue;
                for (int b = 0; b < 3; b++) { u[b] /= lu; w[b] /= lw; }
                float k[3] = { u[1] * w[2] - u[2] * w[1], u[2] * w[0] - u[0] * w[2], u[0] * w[1] - u[1] * w[0] }, c = u[0] * w[0] + u[1] * w[1] + u[2] * w[2];
                if (c < -0.999f) continue;
                // R (column form) turns u onto w: R = I + [k] + [k]^2 / (1 + c); row vectors take its transpose
                float K[3][3] = { { 0.f, -k[2], k[1] }, { k[2], 0.f, -k[0] }, { -k[1], k[0], 0.f } }, R[3][3];
                for (int a = 0; a < 3; a++) for (int b = 0; b < 3; b++) {
                    float kk = K[a][0] * K[0][b] + K[a][1] * K[1][b] + K[a][2] * K[2][b];
                    R[a][b] = (a == b ? 1.f : 0.f) + K[a][b] + kk / (1.f + c);
                }
                float N[3][3];
                for (int a = 0; a < 3; a++) for (int b = 0; b < 3; b++) N[a][b] = M[a][0] * R[b][0] + M[a][1] * R[b][1] + M[a][2] * R[b][2];   // M R^T
                for (int b = 0; b < 3; b++) { float pt = q.top[0] * N[0][b] + q.top[1] * N[1][b] + q.top[2] * N[2][b]; T[b] = A[b] - pt; }
                for (int a = 0; a < 3; a++) for (int b = 0; b < 3; b++) M[a][b] = N[a][b];
                break;
            }
        }
        for (uint32_t a = 0; a < 3; a++) for (uint32_t b = 0; b < 3; b++) X86_MEMF32(m + 16u * a + 4u * b) = M[a][b];
        for (uint32_t b = 0; b < 3; b++) X86_MEMF32(m + 0x30u + 4u * b) = T[b];
        for (uint32_t b = 0; b < 3; b++) X86_MEMF32(at + 4u * b) = x.bind[0] * M[0][b] + x.bind[1] * M[1][b] + x.bind[2] * M[2][b] + T[b];
    }
}
static int burst_cooling(uint8_t* base, GunState* s) {
    if (reloading(base, s)) return 1;
    if (!s || g_burst[s->entry].cooldown <= 0.f || !s->ready) return 0;
    return (int32_t)(X86_MEM32(CLOCK) - s->ready) < 0;
}

// The gun entry of an actor: its entity name ("plr_<internal>" / "plr_alt<Internal>") matches an entry's, or -1.
static int g_gunmiss_logged = 0;
static int gun_entry(uint8_t* base, uint32_t actor) {
    for (uint32_t o = 0; o < 0x800u; o += 4) {
        if (X86_MEM8(actor + o) != 'p' || X86_MEM8(actor + o + 1) != 'l' || X86_MEM8(actor + o + 2) != 'r' || X86_MEM8(actor + o + 3) != '_') continue;
        char t[40]; int n = 0;
        for (; n < 32; n++) { t[n] = (char)X86_MEM8(actor + o + (uint32_t)n); if (!t[n]) break; }
        t[31] = 0;
        for (int e = 0; e < g_gunn; e++) if (ieq(t, (const char*)&g_gun[e][0xA0]) || ieq(t, (const char*)&g_gun[e][0xC0])) return e;
        if (g_gunmiss_logged < 6) { g_gunmiss_logged++; logs("gun: actor "); logn(actor); logs(" is \""); logs(t); logs("\" (at +"); logn(o); logs("), no gun\r\n"); flush_log(); }
        return -1;
    }
    return -1;
}
// v164 (Alex: the power wall attack should home only within about 15 feet, else he just drops down): the wall attack's start
// (sub_000D05B0) aims the dive at [ctl+0x450] - the opponent's place when one is more than 2 m below and 2 m out (no farthest
// limit), else 40 m down and 40 m ahead - and the dive (sub_000D7890) steers to it until it gets there. For a character whose
// .props says "walldive <m>", a power wall attack (motion 0x45) whose target is farther than that across (or that has no
// opponent) is aimed nearly straight down instead (40 m down, 5 m ahead).
static int g_walldive_logged = 0;
X86_FUNC(sub_000D05B0) { g_gb = base;
    uint32_t ctrl = ctx.ecx;
    __imp__sub_000D05B0(ctx, base);
    if (!g_props_any || !gptr(ctrl)) return;
    uint32_t actor = X86_MEM32(ctrl + 0xF4u); int e = gptr(actor) ? props_entry(base, actor) : -1;
    if (e < 0 || !(g_walldive[e] > 0.f) || ck_motion(base, actor) != 0x45u) return;
    float ax = X86_MEMF32(actor + 0xC0u), ay = X86_MEMF32(actor + 0xC4u), az = X86_MEMF32(actor + 0xC8u);
    float dx = X86_MEMF32(ctrl + 0x450u) - ax, dy = X86_MEMF32(ctrl + 0x454u) - ay, dz = X86_MEMF32(ctrl + 0x458u) - az;
    float across = __builtin_sqrtf(dx * dx + dy * dy); int none = dz < -39.f;
    if (none) {      // v165: the game only takes an opponent more than 2 m below; a lower dive takes the nearest fighter below within range too
        uint32_t best = 0; float bd = g_walldive[e];
        for (int i = 0; i < 8; i++) { uint32_t f = g_ckF[i]; if (!gptr(f) || f == actor || !(X86_MEMF32(f + 0x330u) > 1.f) || !(X86_MEMF32(f + 0x32Cu) > 1.f)) continue;
            float fx2 = X86_MEMF32(f + 0xC0u) - ax, fy2 = X86_MEMF32(f + 0xC4u) - ay, fz2 = X86_MEMF32(f + 0xC8u) - az; if (fz2 > -0.5f) continue;
            float a2 = __builtin_sqrtf(fx2 * fx2 + fy2 * fy2); if (a2 <= bd && a2 > 0.5f) { bd = a2; best = f; } }
        if (best) {
            X86_MEMF32(ctrl + 0x450u) = X86_MEMF32(best + 0xC0u); X86_MEMF32(ctrl + 0x454u) = X86_MEMF32(best + 0xC4u); X86_MEMF32(ctrl + 0x458u) = X86_MEMF32(best + 0xC8u);
            if (g_walldive_logged < 30) { g_walldive_logged++; logs("wall dive: opponent "); gl_logf(bd); logs(" m across, less than 2 m below - homes (v165)\r\n"); flush_log(); }
            return;
        }
        if (g_walldive_logged < 30) { g_walldive_logged++; logs("wall dive: no opponent below in range - the normal dive (v166)\r\n"); flush_log(); }
        return;      // v166: the game's own no-target dive (40 m down, 40 m ahead)
    }
    if (!none && across <= g_walldive[e]) { if (g_walldive_logged < 30) { g_walldive_logged++; logs("wall dive: opponent "); gl_logf(across); logs(" m across, homes\r\n"); flush_log(); } return; }
    float fx = X86_MEMF32(actor + 0xA0u), fy = X86_MEMF32(actor + 0xA4u), fl = __builtin_sqrtf(fx * fx + fy * fy); if (fl > 0.001f) { fx /= fl; fy /= fl; } else { fx = fy = 0.f; }
    X86_MEMF32(ctrl + 0x450u) = ax + fx * 40.f; X86_MEMF32(ctrl + 0x454u) = ay + fy * 40.f; X86_MEMF32(ctrl + 0x458u) = az - 40.f;   // v166: the game's no-target dive (was 5 m ahead, nearly straight down)
    if (g_walldive_logged < 30) { g_walldive_logged++; logs("wall dive: "); if (none) logs("no opponent below"); else { logs("opponent "); gl_logf(across); logs(" m across"); } logs(" - out of range, the normal dive (no homing)\r\n"); flush_log(); }
}
// v156: a character whose .props says "nowallup" runs along walls (WallRunHoriz) but never straight up them: sub_000C5470 picks the
// wall run when a wall-running fighter (ability 0x4000000) meets a wall - 1 along it, 2 up it - and its three callers (0xBC9D3,
// 0xBDAA7, 0xBDFE8) start state 0x1a only for 2; a 2 is turned into 0 (no wall run, as for a wall he cannot run on).
static int g_nowall_logged = 0;
X86_FUNC(sub_000C5470) { g_gb = base;
    uint32_t ctrl = ctx.ecx;
    __imp__sub_000C5470(ctx, base);
    if (ctx.eax == 2u && g_props_any) {
        uint32_t actor = X86_MEM32(ctrl + 0xF4u); int e = gptr(actor) ? props_entry(base, actor) : -1;
        if (e >= 0 && g_nowallup[e]) { ctx.eax = 0; if (g_nowall_logged < 4) { g_nowall_logged++; logs("wall run: no run up the wall for this character (.props nowallup)\r\n"); flush_log(); } }
    }
}
// v141: only actors that have a gun keep a state slot, so the stage's drawn objects (breakables, props) can no longer push a
// fighter's gun state out of the 4 slots every frame (its draw progress was lost each time and the gun never came out); an
// actor without a gun is looked up again on each call (a short scan), so one looked at too early is not left without its gun.
static GunState* gun_state(uint8_t* base, uint32_t actor) {
    for (int i = 0; i < 4; i++) if (g_gs[i].actor == actor && g_gs[i].entry >= 0) return &g_gs[i];
    int e = gun_entry(base, actor);
    if (e < 0) return 0;
    int k = -1;
    for (int i = 0; i < 4 && k < 0; i++) if (!g_gs[i].actor || g_gs[i].entry < 0) k = i;
    if (k < 0) k = g_gs_next++ & 3;
    GunState& s = g_gs[k];
    s.actor = actor; s.entry = e; s.progress = 0.f; s.last = 0; s.attack = 0; s.shot = 0; s.ctrl = 0; s.ready = 0; s.reload_due = 0; s.reload_end = 0; s.gren_thrown = 0;
    if (g_gun_logged < 8) { g_gun_logged++; logs("gun: actor "); logn(actor); logs(" has the gun of "); logs((const char*)&g_gun[e][0xA0]); logs("\r\n"); flush_log(); }
    return &s;
}
// skin matrix out = K (4 rows of 3) times skin matrix a, with a's translation (GameCube holstered)
static void holstered(uint8_t* base, uint32_t out, int e, int ko, uint32_t a) {
    for (int r = 0; r < 4; r++) {
        float k0 = gf(e, ko + 12 * r), k1 = gf(e, ko + 12 * r + 4), k2 = gf(e, ko + 12 * r + 8);
        for (uint32_t c = 0; c < 3; c++) {
            float v = k0 * X86_MEMF32(a + 4u * c) + k1 * X86_MEMF32(a + 0x10u + 4u * c) + k2 * X86_MEMF32(a + 0x20u + 4u * c);
            if (r == 3) v += X86_MEMF32(a + 0x30u + 4u * c);
            X86_MEMF32(out + 0x10u * (uint32_t)r + 4u * c) = v;
        }
    }
}
// bone position out = bind position (entry offset bo) times skin matrix m, with its translation (GameCube placed)
static void placed(uint8_t* base, uint32_t out, int e, int bo, uint32_t m) {
    float x = gf(e, bo), y = gf(e, bo + 4), z = gf(e, bo + 8);
    for (uint32_t c = 0; c < 3; c++)
        X86_MEMF32(out + 4u * c) = x * X86_MEMF32(m + 4u * c) + y * X86_MEMF32(m + 0x10u + 4u * c) + z * X86_MEMF32(m + 0x20u + 4u * c) + X86_MEMF32(m + 0x30u + 4u * c);
}

// The arm's reach for the holster (GameCube gun.s reach), at weight w: the hand moves toward where the holstered gun puts it (a
// two-bone turn of the upper arm and forearm about their joints) and turns toward the gun's holstered orientation. Each moved
// bone's skin matrix and position turn about the joint. Vectors are row vectors (p' = p R), R three rows of three.
struct V3 { float x, y, z; };
static const float R_EPS = 1e-4f, R_TINY = 1e-12f;
static float rsqrt_(float x) { return 1.f / __builtin_sqrtf(x); }
static V3 v3(float x, float y, float z) { V3 r = { x, y, z }; return r; }
static V3 vsub(V3 a, V3 b) { return v3(a.x - b.x, a.y - b.y, a.z - b.z); }
static V3 vmad(V3 a, float k, V3 b) { return v3(a.x + k * b.x, a.y + k * b.y, a.z + k * b.z); }
static float vdot(V3 a, V3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
static float vlen(V3 a) { float d = vdot(a, a); return d <= R_TINY ? 0.f : d * rsqrt_(d); }
static float vunit(V3* out, V3 a) { float d = vdot(a, a); if (d <= R_TINY) return 0.f; float k = rsqrt_(d); *out = v3(a.x * k, a.y * k, a.z * k); return d * k; }
static V3 xf(uint8_t* base, V3 p, uint32_t m) {   // p times skin matrix m, with its translation
    V3 r;
    r.x = p.x * X86_MEMF32(m + 0u) + p.y * X86_MEMF32(m + 0x10u) + p.z * X86_MEMF32(m + 0x20u) + X86_MEMF32(m + 0x30u);
    r.y = p.x * X86_MEMF32(m + 4u) + p.y * X86_MEMF32(m + 0x14u) + p.z * X86_MEMF32(m + 0x24u) + X86_MEMF32(m + 0x34u);
    r.z = p.x * X86_MEMF32(m + 8u) + p.y * X86_MEMF32(m + 0x18u) + p.z * X86_MEMF32(m + 0x28u) + X86_MEMF32(m + 0x38u);
    return r;
}
static V3 rotp(V3 p, const float* R, V3 c) {
    float dx = p.x - c.x, dy = p.y - c.y, dz = p.z - c.z;
    return v3(c.x + dx * R[0] + dy * R[3] + dz * R[6], c.y + dx * R[1] + dy * R[4] + dz * R[7], c.z + dx * R[2] + dy * R[5] + dz * R[8]);
}
static void qnorm(float* q) {
    float d = q[0] * q[0] + q[1] * q[1] + q[2] * q[2] + q[3] * q[3];
    if (d <= R_TINY) { q[0] = 1.f; q[1] = q[2] = q[3] = 0.f; return; }
    float k = rsqrt_(d); for (int i = 0; i < 4; i++) q[i] *= k;
}
static void qrot(float* q, V3 a, V3 b) {
    q[0] = 1.f + vdot(a, b); q[1] = a.y * b.z - a.z * b.y; q[2] = a.z * b.x - a.x * b.z; q[3] = a.x * b.y - a.y * b.x;
    qnorm(q);
}
static void qmat(float* R, const float* q) {
    float w = q[0], x = q[1], y = q[2], z = q[3], x2 = x + x, y2 = y + y, z2 = z + z;
    float xx = x * x2, yy = y * y2, zz = z * z2;
    R[0] = 1.f - (yy + zz); R[4] = 1.f - (xx + zz); R[8] = 1.f - (xx + yy);
    float a = x * y2, b = w * z2; R[1] = a + b; R[3] = a - b;
    a = x * z2; b = w * y2; R[2] = a - b; R[6] = a + b;
    a = y * z2; b = w * x2; R[5] = a + b; R[7] = a - b;
}
static void mquat(float* q, const float* M) {
    float f4 = 1.f + M[0] + M[4] + M[8], f5 = 1.f + M[0] - M[4] - M[8], f6 = 1.f - M[0] + M[4] - M[8], f7 = 1.f - M[0] - M[4] + M[8];
    float f8 = M[5] - M[7], f9 = M[5] + M[7], f10 = M[6] - M[2], f11 = M[6] + M[2], f12 = M[1] - M[3], f13 = M[1] + M[3];
    int k = 0; float best = f4;
    if (f5 > best) { k = 1; best = f5; }
    if (f6 > best) { k = 2; best = f6; }
    if (f7 > best) k = 3;
    if (k == 0) { q[0] = f4; q[1] = f8; q[2] = f10; q[3] = f12; }
    else if (k == 1) { q[0] = f8; q[1] = f5; q[2] = f13; q[3] = f11; }
    else if (k == 2) { q[0] = f10; q[1] = f13; q[2] = f6; q[3] = f9; }
    else { q[0] = f12; q[1] = f11; q[2] = f9; q[3] = f7; }
    if (q[0] < 0.f) for (int i = 0; i < 4; i++) q[i] = -q[i];
    qnorm(q);
}
// turns each bone below n with its bit set in the entry's mask at mo about c by R: skin matrices and positions
static void apply_turn(uint8_t* base, uint32_t mats, uint32_t pos, int e, int mo, const float* R, V3 c, int n) {
    V3 zero = v3(0.f, 0.f, 0.f);
    for (int b = 0; b < n && b < 128; b++) {
        if (!((g_gun[e][mo + (b >> 3)] >> (b & 7)) & 1)) continue;
        if (g_burst[e].superthrow == 2 && g_prop[e].ok && b == g_prop[e].bone && !g_prop_held[e]) continue;   // v163: the holstered super throw gun stays in its holster, the arm turning without it
        uint32_t m = mats + 64u * (uint32_t)b;
        for (uint32_t r = 0; r < 4; r++) {
            uint32_t at = m + 0x10u * r;
            V3 v = v3(X86_MEMF32(at), X86_MEMF32(at + 4u), X86_MEMF32(at + 8u));
            v = rotp(v, R, r < 3 ? zero : c);
            X86_MEMF32(at) = v.x; X86_MEMF32(at + 4u) = v.y; X86_MEMF32(at + 8u) = v.z;
        }
        uint32_t p = pos + 16u * (uint32_t)b;
        V3 v = rotp(v3(X86_MEMF32(p), X86_MEMF32(p + 4u), X86_MEMF32(p + 8u)), R, c);
        X86_MEMF32(p) = v.x; X86_MEMF32(p + 4u) = v.y; X86_MEMF32(p + 8u) = v.z;
    }
}
static V3 gv(int e, int o) { return v3(gf(e, o), gf(e, o + 4), gf(e, o + 8)); }
static void reach(uint8_t* base, uint32_t model, int e, uint32_t gunm, float w) {
    uint32_t mats = X86_MEM32(model + 0x64u), pos = X86_MEM32(model + 0xB0u);
    int n = g_gun[e][3];
    uint32_t hand = mats + 64u * g_gun[e][1];
    float R[9], q[4];
    V3 s = xf(base, gv(e, 0x48), mats + 64u * g_gun[e][5]);   // shoulder (upper arm)
    V3 el = xf(base, gv(e, 0x54), mats + 64u * g_gun[e][6]);  // elbow (forearm)
    V3 h = xf(base, gv(e, 0x60), hand);                        // hand
    V3 t = xf(base, gv(e, 0x60), gunm);                        // where the holstered gun puts the hand
    t = vmad(h, w, vsub(t, h));
    V3 up = vsub(el, s);
    float l1 = vlen(up), l2 = vlen(vsub(h, el)), d;
    V3 dir;
    if ((d = vunit(&dir, vsub(t, s))) > R_EPS) {
        float lo = (l1 > l2 ? l1 - l2 : l2 - l1) + R_EPS, hi = l1 + l2 - R_EPS;
        if (d < lo) d = lo;
        if (d > hi) d = hi;
        V3 bend;
        if (vunit(&bend, vmad(up, -vdot(up, dir), dir)) > R_EPS) {
            float c = (l1 * l1 + d * d - l2 * l2) / (2.f * l1 * d);
            if (c > 1.f) c = 1.f;
            if (c < -1.f) c = -1.f;
            float s2 = 1.f - c * c, sn = s2 > R_TINY ? s2 * rsqrt_(s2) : 0.f;
            V3 ne = vmad(vmad(s, c * l1, dir), sn * l1, bend);   // the new elbow
            V3 nh = vmad(s, d, dir);                             // the new hand
            V3 a, b;
            vunit(&a, up);
            vunit(&b, vsub(ne, s));
            qrot(q, a, b); qmat(R, q);
            apply_turn(base, mats, pos, e, 0x70, R, s, n);
            h = rotp(h, R, s);
            vunit(&a, vsub(h, ne)); vunit(&b, vsub(nh, ne));
            qrot(q, a, b); qmat(R, q);
            apply_turn(base, mats, pos, e, 0x80, R, ne, n);
        }
    }
    // the hand turns toward the holstered gun's orientation: M = H^T G (3x3), as a quaternion blended from no turn by w
    float M[9];
    for (int i = 0; i < 3; i++) for (int j = 0; j < 3; j++) {
        float v = 0.f;
        for (uint32_t r = 0; r < 3; r++) v += X86_MEMF32(hand + 0x10u * r + 4u * (uint32_t)i) * X86_MEMF32(gunm + 0x10u * r + 4u * (uint32_t)j);
        M[3 * i + j] = v;
    }
    mquat(q, M);
    q[0] = q[0] * w + (1.f - w); q[1] *= w; q[2] *= w; q[3] *= w;
    qnorm(q); qmat(R, q);
    V3 hp = xf(base, gv(e, 0x60), hand);
    apply_turn(base, mats, pos, e, 0x90, R, hp, n);
}
static int g_drawn_logged = 0; static int g_cutgun_logged = 0; static int g_gunnodes_logged = 0; static int g_throwgun_logged = 0; static float g_prop_bind[3] = { 0.644f, -0.022f, 1.643f };   // Daredevil's bone 39 at bind
static void gun_pose(X86Context& ctx, uint8_t* base, uint32_t model, uint32_t actor) {
    GunState* s = gun_state(base, actor);
    if (!s) return;
    int e = s->entry;
    uint32_t data = X86_MEM32(model), mats = X86_MEM32(model + 0x64u), pos = X86_MEM32(model + 0xB0u);
    if (!gptr(data) || !gptr(mats) || !gptr(pos) || X86_MEM8(data + 9u) < g_gun[e][3]) {
        if (g_gunnodes_logged < 3) { g_gunnodes_logged++; logs("gun: model of "); logs((const char*)&g_gun[e][0xA0]); logs(" has "); logn(gptr(data) ? X86_MEM8(data + 9u) : 0); logs(" nodes, the gun needs "); logn(g_gun[e][3]); logs("\r\n"); flush_log(); }
        return;
    }
    // v146: the grenade (a prop bone) shows in the hand only during the far super attack, until it is thrown; otherwise it is
    // drawn shrunk to nothing inside the forearm
    { int gb = g_burst[e].grenade;
      if (gb > 0 && gb < (int)X86_MEM8(data + 9u)) {
          uint32_t an = anim_of(base, actor), mo = gptr(an) ? X86_MEM32(an + 0x44u) : 0;
          static uint32_t s_sja = 0; if (!s_sja) s_sja = ck_state(base, "SuperJumpAttack");   // v169: the air super throws it too (Punisher); 0 = not found yet
          int throwing = gptr(an) && X86_MEM32(an + 0x48u) && (mo == 0x33u || (s_sja && mo == s_sja));
          if (!throwing) s->gren_thrown = 0;
          if (!throwing || s->gren_thrown) {
              uint32_t m = mats + 64u * (uint32_t)gb, at = pos + 16u * (uint32_t)gb;
              for (uint32_t r = 0; r < 3; r++) for (uint32_t c = 0; c < 3; c++) X86_MEMF32(m + 16u * r + 4u * c) = 0.f;
              for (uint32_t c = 0; c < 3; c++) X86_MEMF32(m + 0x30u + 4u * c) = X86_MEMF32(at + 4u * c);
          }
      } }
    props_pose(base, g_gun_px[e], actor, data, mats, pos);   // v152
    uint32_t now = X86_MEM32(CLOCK), dt = s->last ? now - s->last : 0;
    if (dt > 100u) dt = 100u;
    s->last = now;
    int on = (g_zn ? z_live(ctx, base, actor, 128) != 0 : 0) || reloading(base, s);
    // v151: in the hand, at once, while a cutscene plays (the intro or victory clip holds it); put away by the usual reach after
    if (g_burst[e].cutscene && X86_MEM32(CUT_STARTED) > X86_MEM32(CUT_FINISHED)) {
        on = 1; s->progress = 1.f;
        if (!g_cutgun_logged) { g_cutgun_logged = 1; logs("gun: in the hand for a cutscene\r\n"); flush_log(); }
    }
    // v145: a gun the super throw shoots is in the hand for the whole throw, at once (no reach to the holster mid-throw)
    if (g_burst[e].superthrow) {
        uint32_t an = anim_of(base, actor), mo = gptr(an) ? X86_MEM32(an + 0x44u) : 0;
        int thr = gptr(an) && X86_MEM32(an + 0x48u) && mo >= 0xA2u && mo <= 0xA4u;
        if (!thr && gptr(an) && X86_MEM32(an + 0x48u)) for (int i = 0; i < g_prop[e].nalso; i++) if (g_prop[e].ok && mo == (uint32_t)g_prop[e].also[i]) thr = 1;   // v155
        int ah = -1; if (thr && gptr(an)) for (int i = 0; i < g_prop[e].nah; i++) if (g_prop[e].ok && mo == (uint32_t)g_prop[e].ah_mo[i]) ah = i;   // v173
        if (g_burst[e].superthrow == 2) {
            // v147: the super throw's own gun (bone 39) rides the hand during the throw and is shrunk to nothing otherwise; the gun stays holstered
            const GunProp& q = g_prop[e];
            g_prop_held[e] = thr;   // v163
            const uint32_t pb = q.ok ? (uint32_t)q.bone : 39u;   // v154: the .gunprop "bone" (39 before)
            if (pb < (uint32_t)X86_MEM8(data + 9u)) {
                uint32_t m = mats + 64u * pb, at = pos + 16u * pb;
                float M[3][3], T[3];
                int placed_ok = 0;
                if (thr && q.ok && 0) {   // v149: the throw itself aims the hand (ImperfectLab), so the gun just rides it
                    // v148: aimed level straight ahead (the model's +y) from the hand, its top up: rows of B^T [f; z; f x z]
                    const float f[3] = { 0.f, 1.f, 0.f }, z[3] = { 0.f, 0.f, 1.f }, sz[3] = { 1.f, 0.f, 0.f };   // f x z = (1,0,0)
                    float s0[3] = { q.b[1] * q.u[2] - q.b[2] * q.u[1], q.b[2] * q.u[0] - q.b[0] * q.u[2], q.b[0] * q.u[1] - q.b[1] * q.u[0] };
                    for (int i = 0; i < 3; i++) for (int j = 0; j < 3; j++) M[i][j] = q.b[i] * f[j] + q.u[i] * z[j] + s0[i] * sz[j];
                    uint32_t hm = mats + 64u * g_gun[e][1];
                    float hw[3];
                    for (uint32_t c = 0; c < 3; c++) hw[c] = q.hand[0] * X86_MEMF32(hm + 4u * c) + q.hand[1] * X86_MEMF32(hm + 0x10u + 4u * c) + q.hand[2] * X86_MEMF32(hm + 0x20u + 4u * c) + X86_MEMF32(hm + 0x30u + 4u * c);
                    for (int c = 0; c < 3; c++) T[c] = hw[c] - (q.hand[0] * M[0][c] + q.hand[1] * M[1][c] + q.hand[2] * M[2][c]);
                    placed_ok = 1;
                    if (!g_throwgun_logged) { g_throwgun_logged = 1; logs("gun: the super throw's own gun aimed in the hand\r\n"); flush_log(); }
                } else if (thr) {
                    uint32_t hb = q.ok && q.handbone > 0 && q.handbone < (int)X86_MEM8(data + 9u) ? (uint32_t)q.handbone : (uint32_t)g_gun[e][1];
                    if (ah >= 0 && q.ah_hand[ah] > 0 && q.ah_hand[ah] < (int)X86_MEM8(data + 9u)) hb = (uint32_t)q.ah_hand[ah];   // v173
                    uint32_t hm = mats + 64u * hb;
                    for (int i = 0; i < 3; i++) { for (int j = 0; j < 3; j++) M[i][j] = X86_MEMF32(hm + 16u * i + 4u * j); T[i] = X86_MEMF32(hm + 0x30u + 4u * i); }
                    if (ah >= 0) {   // v173: H then the hand's skin matrix (as the .props grips)
                        const float* H = q.ah_H[ah]; float Mm[3][3], Tt[3];
                        for (int a = 0; a < 3; a++) for (int b2 = 0; b2 < 3; b2++) Mm[a][b2] = H[3 * a] * M[0][b2] + H[3 * a + 1] * M[1][b2] + H[3 * a + 2] * M[2][b2];
                        for (int b2 = 0; b2 < 3; b2++) Tt[b2] = H[9] * M[0][b2] + H[10] * M[1][b2] + H[11] * M[2][b2] + T[b2];
                        for (int a = 0; a < 3; a++) { for (int b2 = 0; b2 < 3; b2++) M[a][b2] = Mm[a][b2]; T[a] = Tt[a]; }
                        static int s_ah_logged = 0; if (s_ah_logged < 2) { s_ah_logged++; logs("gun: super throw gun in its own hand for this move (alsohand)\r\n"); flush_log(); }
                    }
                    placed_ok = 1;
                } else if (q.ok && q.thigh > 0 && q.thigh < (int)X86_MEM8(data + 9u)) {
                    // v148: in the thigh holster: H then the thigh's skin matrix
                    uint32_t tm = mats + 64u * (uint32_t)q.thigh;
                    float Tm[3][3], Tt[3];
                    for (int i = 0; i < 3; i++) { for (int j = 0; j < 3; j++) Tm[i][j] = X86_MEMF32(tm + 16u * i + 4u * j); Tt[i] = X86_MEMF32(tm + 0x30u + 4u * i); }
                    for (int i = 0; i < 3; i++) for (int j = 0; j < 3; j++) M[i][j] = q.H[3 * i] * Tm[0][j] + q.H[3 * i + 1] * Tm[1][j] + q.H[3 * i + 2] * Tm[2][j];
                    for (int j = 0; j < 3; j++) T[j] = q.H[9] * Tm[0][j] + q.H[10] * Tm[1][j] + q.H[11] * Tm[2][j] + Tt[j];
                    placed_ok = 1;
                }
                if (placed_ok) {
                    for (uint32_t r = 0; r < 3; r++) for (uint32_t c = 0; c < 3; c++) X86_MEMF32(m + 16u * r + 4u * c) = M[r][c];
                    for (uint32_t c = 0; c < 3; c++) X86_MEMF32(m + 0x30u + 4u * c) = T[c];
                    float x = q.ok ? q.bind[0] : g_prop_bind[0], y = q.ok ? q.bind[1] : g_prop_bind[1], zz = q.ok ? q.bind[2] : g_prop_bind[2];
                    for (uint32_t c = 0; c < 3; c++) X86_MEMF32(at + 4u * c) = x * M[0][c] + y * M[1][c] + zz * M[2][c] + T[c];
                } else {
                    for (uint32_t r = 0; r < 3; r++) for (uint32_t c = 0; c < 3; c++) X86_MEMF32(m + 16u * r + 4u * c) = 0.f;
                    for (uint32_t c = 0; c < 3; c++) X86_MEMF32(m + 0x30u + 4u * c) = X86_MEMF32(at + 4u * c);
                }
            }
        } else if (thr) {
            on = 1; s->progress = 1.f;
            if (!g_throwgun_logged) { g_throwgun_logged = 1; logs("gun: drawn for the super throw\r\n"); flush_log(); }
        }
    }
    float step = (float)dt * gf(e, 0x6C), p = s->progress + (on ? step : -step);
    if (p > 1.f) p = 1.f;
    if (p < 0.f) p = 0.f;
    s->progress = p;
    uint32_t gunm = mats + 64u * g_gun[e][0], anchor = mats + 64u * g_gun[e][2];
    holstered(base, gunm, e, 0x18, anchor);
    // the arm reaches for the holster up to halfway and back (smoothstep of 2p, or of 2 - 2p past halfway)
    float f6 = p < 0.5f ? p + p : 2.f - (p + p), wgt = f6 * f6 * (3.f - (f6 + f6));
    if (wgt > 0.f) reach(base, model, e, gunm, wgt);
    if (p >= 0.5f) {
        if (!g_drawn_logged) { g_drawn_logged = 1; logs("gun: drawn\r\n"); flush_log(); }
        uint32_t hand = mats + 64u * g_gun[e][1];
        for (uint32_t k = 0; k < 16; k++) X86_MEM32(gunm + 4u * k) = X86_MEM32(hand + 4u * k);
        uint8_t sw = g_gun[e][7];
        if (sw != 0xff) {
            uint32_t swm = mats + 64u * sw;
            holstered(base, swm, e, 0xE0, anchor);
            placed(base, pos + 16u * sw, e, 0x110, swm);
        }
    }
    placed(base, pos + 16u * g_gun[e][0], e, 0x0C, gunm);
}

// Shots (GameCube gun_play, gun_motion, gun_pressed): while the gun is drawn, a one-shot attack or ranged attack other than a rise
// attack plays the shot instead (on the ground action1 0x14E, in the air action2 0x14F) and takes its energy, or nothing plays while
// the gun is still coming out or the bar is short. The motion the anim records (+0x44 of [[actor+0x1CC]+0xB8], GameCube +68) is
// then set back to the attack it plays for, so the attack state treats the shot as that attack (the Xbox reads it inline, so this
// stands in for GameCube's hook of the actor's-motion accessor). The shot's bullet event and its projectile pick 86 (gunpick.cpp)
// launch the bullet as an attack's projectile would.
static const uint32_t SHOT_GROUND = 0x14Eu, SHOT_AIR = 0x14Fu;
static int is_attack(uint32_t m) {
    if (m >= 0x60u && m <= 0x63u) return 1;
    return m >= 0x27u && m <= 0x40u && m != 0x2Eu && m != 0x36u && m != 0x3Au && m != 0x3Du;
}
static uint32_t anim_of(uint8_t* base, uint32_t actor) { uint32_t m = X86_MEM32(actor + 0x1CCu); return gptr(m) ? X86_MEM32(m + 0xB8u) : 0; }
static int shooting(uint8_t* base, GunState* s) {
    uint32_t a = anim_of(base, s->actor);
    return s->shot && gptr(a) && X86_MEM32(a + 0x48u) && X86_MEM32(a + 0x44u) == s->attack;
}
static GunState* gun_known(uint32_t actor);
static int ground_shot(uint8_t* base, uint32_t actor);
static int g_shot_logged = 0;
X86_FUNC(sub_0009F910) { g_gb = base;
    uint32_t actor = ctx.ecx, motion = X86_MEM32(ctx.esp + 4u), type = X86_MEM32(ctx.esp + 8u);
    if (g_shn && motion == 0x33u && shield_away(base, actor)) { ctx.eax = 0xFFFFFFFFu; ctx.esp += 4u + 0x18u; return; }
    if (g_gunn && type == 0 && (motion == 5u || motion == 0x13u || (motion >= 0x22u && motion <= 0x25u))) {
        GunState* q = gun_known(actor);
        if (q && ground_shot(base, actor)) { ctx.eax = 0xFFFFFFFFu; ctx.esp += 4u + 0x18u; return; }
    }
    { uint32_t set = X86_MEM32(ctx.esp + 0x10u), ns = imp_play_set(base, actor, motion, set); if (ns != set) X86_MEM32(ctx.esp + 0x10u) = ns; }
    GunState* s = (g_gunn && type == 0 && is_attack(motion)) ? gun_state(base, actor) : 0;
    if (!s || !(g_zn && z_live(ctx, base, actor, 128))) { __imp__sub_0009F910(ctx, base); return; }
    int e = s->entry;
    float cost = gf(e, 8);
    if (s->progress < 1.f || burst_cooling(base, s) || energy(ctx, base, actor) < cost) { ctx.eax = 0xFFFFFFFFu; ctx.esp += 4u + 0x18u; return; }   // nothing plays
    use_energy(ctx, base, actor, cost);
    uint32_t shot = (motion <= 0x36u || motion == 0x60u || motion == 0x61u) ? SHOT_GROUND : SHOT_AIR;
    X86_MEM32(ctx.esp + 4u) = shot;
    __imp__sub_0009F910(ctx, base);
    if (ctx.eax != 0xFFFFFFFFu) {
        uint32_t a = anim_of(base, actor);
        if (gptr(a)) X86_MEM32(a + 0x44u) = motion;
        s->attack = motion; s->shot = shot;
        if (g_shot_logged < 6) { g_shot_logged++; logs("gun: shot for attack "); logn(motion); logs(shot == SHOT_GROUND ? " (ground)\r\n" : " (air)\r\n"); flush_log(); }
    } else if (g_shot_logged < 6) { g_shot_logged++; logs("gun: the shot motion did not play (missing from the motion set?)\r\n"); flush_log(); }
}
static const uint32_t SHOT_RELOAD = 0x152u;   // action5: the gun's reload (v144), mixed over the stand, walk or run
static const uint32_t SHOT_RUN = 0x150u, SHOT_WALK = 0x151u, ST_STAND = 2u, ST_WALK = 3u, ST_RUN = 4u;
static const uint32_t PICK = 0x429u, PICK2 = 0x42Au, MUZZLE_AT = 0x42Bu, MUZZLE_KIND_AT = 0x42Cu, MAGIC_COST = 0x434u;
static GunState* gun_known(uint32_t actor) { for (int i = 0; i < 4; i++) if (g_gs[i].actor == actor && g_gs[i].entry >= 0) return &g_gs[i]; return 0; }
// the real motion is a ground shot (standing, walking or running) and still playing
static int ground_shot(uint8_t* base, uint32_t actor) {
    uint32_t a = anim_of(base, actor);
    if (!gptr(a) || !X86_MEM32(a + 0x48u)) return 0;
    uint32_t m = X86_MEM32(a + 0x44u);
    return m == SHOT_GROUND || m == SHOT_RUN || m == SHOT_WALK || m == SHOT_RELOAD;
}
static int any_shot(uint8_t* base, GunState* s) { return ground_shot(base, s->actor) || shooting(base, s) || (anim_of(base, s->actor) && X86_MEM32(anim_of(base, s->actor) + 0x44u) == SHOT_AIR && X86_MEM32(anim_of(base, s->actor) + 0x48u)); }
static int in_move_state(uint8_t* base, uint32_t ctrl) { uint8_t st = X86_MEM8(ctrl + 0x18u); return st >= ST_STAND && st <= ST_RUN; }
// drawn and the shot's energy taken (GameCube charge)
static int charge(X86Context& ctx, uint8_t* base, GunState* s) {
    float cost = gf(s->entry, 8);
    if (s->progress < 1.f || burst_cooling(base, s) || energy(ctx, base, s->actor) < cost) return 0;
    use_energy(ctx, base, s->actor, cost);
    return 1;
}
static uint32_t call_play(X86Context& ctx, uint8_t* base, uint32_t actor, uint32_t motion) {
    X86Context saved = ctx;
    X86_PUSH32(0xBF800000u); X86_PUSH32(0x40F00000u); X86_PUSH32(0u); X86_PUSH32(0x41F00000u); X86_PUSH32(0u); X86_PUSH32(motion);
    X86_PUSH32(0u);
    ctx.ecx = actor;
    __imp__sub_0009F910(ctx, base);
    uint32_t r = ctx.eax;
    ctx = saved;
    return r;
}
static int g_move_logged = 0, g_event_logged = 0, g_reload_logged = 0;
// GameCube gun_pressed: while the gun is drawn the ranged attack (1) is never pressed and attack (2) isn't during a shot. In Stand,
// Walk and Run an attack plays the shot here (the arm aimed over the stand, walk or run) and answers no, so the actor moves on.
// v133 (Alex: "The throw crashed the game", Black Widow's new rana throw): marvelnemesis.log "exception C0000005 ... read guest
// 00000018" in sub_00040760 called from sub_0008D490 (a controller's line-of-sight ray, 0x440D0 flags 0x1F, called every frame from
// sub_000830xx): the ray hit something whose shape pointer [hit+0x30] is 0 and the game reads its type byte. Now: no shape = no
// owner (returns 0, which the caller takes as "not my target"). Logged with the caller and the first ones' details.
static uint32_t g_nullhit = 0;
X86_FUNC(sub_00040760) {
    if (X86_MEM32(ctx.ecx + 0x30u) == 0u) {
        if (g_nullhit < 12u) { g_nullhit++; logs("ray guard: a hit with no shape (caller "); logx(X86_MEM32(ctx.esp)); logs(", hit "); logx(ctx.ecx); logs(") - taken as no owner\r\n"); flush_log(); }
        ctx.eax = 0; ctx.esp += 4u; return;
    }
    __imp__sub_00040760(ctx, base);
}
X86_FUNC(sub_000B2F70) { g_gb = base;
    uint32_t ctrl = ctx.ecx, action = X86_MEM32(ctx.esp + 4u), actor = X86_MEM32(ctrl + 0xF4u);
    if (g_ck.phase && gptr(actor) && (actor == g_ck.att || actor == g_ck.vic)) { ctx.eax = 0; ctx.esp += 8u; return; }      // v131: no buttons during the chair move
    // v144: the reload a burst left due plays once the shot is over and the fighter stands, walks or runs (after landing from an air shot)
    if (g_gunn && gptr(actor)) {
        GunState* r = gun_known(actor);
        if (r && r->reload_due && in_move_state(base, ctrl)) {
            uint32_t a = anim_of(base, actor), m = gptr(a) ? X86_MEM32(a + 0x44u) : 0;
            int busy = gptr(a) && X86_MEM32(a + 0x48u) && (m == SHOT_GROUND || m == SHOT_RUN || m == SHOT_WALK || m == SHOT_AIR);
            if (!busy) {
                uint32_t got = call_play(ctx, base, actor, SHOT_RELOAD);
                r->reload_due = 0; r->shot = SHOT_RELOAD; r->ctrl = ctrl;
                r->reload_end = X86_MEM32(CLOCK) + (uint32_t)(g_burst[r->entry].reload * 1000.f); if (!r->reload_end) r->reload_end = 1;
                if (g_reload_logged < 4) { g_reload_logged++; logs(got == 0xFFFFFFFFu ? "gun: the reload did not play (action5 missing from the motion set?)\r\n" : "gun: reload\r\n"); flush_log(); }
            }
        }
    }
    if (g_shn && action == 1u && gptr(actor) && shield_away(base, actor)) { __imp__sub_000B2F70(ctx, base); ctx.eax = 0; return; }
    GunState* s = (g_gunn && (action == 1u || action == 2u) && gptr(actor)) ? gun_known(actor) : 0;
    if (!s || !(g_zn && z_live(ctx, base, actor, 128))) { __imp__sub_000B2F70(ctx, base); return; }
    s->ctrl = ctrl;
    if (action == 1u || any_shot(base, s)) { ctx.eax = 0; ctx.esp += 8u; return; }
    int held = 0;
    if (g_gun[s->entry][4] & 1) {   // the machine gun: attack counts as pressed while the ranged attack (attack held) is held
        X86Context saved = ctx;
        X86_PUSH32(1u); X86_PUSH32(0u); ctx.ecx = ctrl;
        sub_00096A40(ctx, base);
        held = ctx.eax != 0;
        ctx = saved;
    }
    __imp__sub_000B2F70(ctx, base);   // pops its argument
    if (held) ctx.eax = 1;
    if (!ctx.eax || !in_move_state(base, ctrl)) return;
    ctx.eax = 0;
    if (!charge(ctx, base, s)) return;
    uint8_t st = X86_MEM8(ctrl + 0x18u);
    uint32_t shot = st == ST_STAND ? SHOT_GROUND : st == ST_WALK ? SHOT_WALK : SHOT_RUN;
    s->attack = 0; s->shot = shot;
    uint32_t r = call_play(ctx, base, actor, shot);
    if (g_move_logged < 6) { g_move_logged++; logs("gun: shot on the move, state "); logn(st); logs(r == 0xFFFFFFFFu ? " (did not play)\r\n" : "\r\n"); flush_log(); }
}
// v195 (GameCube shot.s): an ImperfectLab shot from a prop. Event 0x4E 89 keeps the controller's pick, launch effect, marker and
// kind (+0x429-0x42C) and its launch energy (+0x434), and picks index 88 (PLAYER field 178) with no energy; 90 puts them back, so
// the move's own launches are unchanged.
struct ShotKeep { uint32_t ctrl; uint8_t b[4]; float cost; };
static ShotKeep g_shotkeep[8];
static void shot_pick(uint8_t* base, uint32_t ctrl, uint32_t v) {
    ShotKeep* k = 0;
    for (int i = 0; i < 8 && !k; i++) if (g_shotkeep[i].ctrl == ctrl) k = &g_shotkeep[i];
    if (v == 89u) {
        for (int i = 0; i < 8 && !k; i++) if (!g_shotkeep[i].ctrl) k = &g_shotkeep[i];
        if (!k) k = &g_shotkeep[0];
        k->ctrl = ctrl; for (uint32_t j = 0; j < 4; j++) k->b[j] = X86_MEM8(ctrl + PICK + j); k->cost = X86_MEMF32(ctrl + MAGIC_COST);
        X86_MEM8(ctrl + PICK) = 88; X86_MEMF32(ctrl + MAGIC_COST) = 0.f;
    } else if (k) {
        for (uint32_t j = 0; j < 4; j++) X86_MEM8(ctrl + PICK + j) = k->b[j];
        X86_MEMF32(ctrl + MAGIC_COST) = k->cost; k->ctrl = 0;
    }
    static int s_logged = 0; if (s_logged < 6) { s_logged++; logs(v == 89u ? "shot: picked field 178\r\n" : k ? "shot: the move's own pick back\r\n" : "shot: nothing kept to put back\r\n"); flush_log(); }
}
// GameCube gun_event: Stand, Walk and Run drop a bullet event (0x04), so during a ground shot the bullet launches here from the
// muzzle at the opponent (pick 86, the muzzle attachment 3 of kind 0x15), as the attack states would. Its launch effect is field
// 94 + the .gun entry's byte 0x11C (v193), the muzzle flash's, which the attack states' clips pick with event 0x50.
X86_FUNC(sub_000BFB40) { g_gb = base;
    uint32_t ctrl = ctx.ecx, ev = X86_MEM32(ctx.esp + 8u), actor;
    if (ev == 0x4Eu && (X86_MEM32(ctx.esp + 12u) == 89u || X86_MEM32(ctx.esp + 12u) == 90u)) {
        shot_pick(base, ctrl, X86_MEM32(ctx.esp + 12u));
        ctx.eax = 1; ctx.esp += 4u + 0x10u; return;
    }
    if (g_gren_any && ev == 0x4Eu && X86_MEM32(ctx.esp + 12u) == 88u) {   // v194: a grenade throw's pick: PLAYER field 177 (the game clamps picks to 0-3)
        X86_MEM8(ctrl + PICK) = 87;
        static int s_pick_logged = 0; if (s_pick_logged < 4) { s_pick_logged++; logs("grenade: throw picked\r\n"); flush_log(); }
        ctx.eax = 1; ctx.esp += 4u + 0x10u; return;
    }
    if (g_gunn && ev == 4u && in_move_state(base, ctrl) && gptr(actor = X86_MEM32(ctrl + 0xF4u)) && gun_known(actor) && ground_shot(base, actor)) {
        X86_MEM8(ctrl + PICK) = 86; X86_MEM8(ctrl + PICK2) = g_gun[gun_known(actor)->entry][0x11C]; X86_MEMF32(ctrl + MAGIC_COST) = 0.f;   // v193: the muzzle flash's launch effect
        X86_MEM8(ctrl + MUZZLE_AT) = 3; X86_MEM8(ctrl + MUZZLE_KIND_AT) = 0x15;
        X86Context saved = ctx;
        X86_PUSH32(0u); X86_PUSH32(1u); X86_PUSH32(0u); X86_PUSH32(0u); X86_PUSH32(0u);
        ctx.ecx = ctrl;
        sub_000CCD90(ctx, base);
        X86_MEM8(ctrl + PICK2) = 0;   // v193: the flash's index isn't left for a later launch that doesn't set its own
        ctx = saved;
        if (g_event_logged < 6) { g_event_logged++; logs("gun: bullet on the move\r\n"); flush_log(); }
        ctx.eax = 1; ctx.esp += 4u + 0x10u; return;
    }
    __imp__sub_000BFB40(ctx, base);
}
// v142: a gun's bullets go straight out along the aim, as the shot pose holds the gun, instead of turning to the opponent. The
// launch (sub_000CCD90) aims a projectile from its marker at a target: the locked-on one when its first argument asks, else one
// picked in a cone in front (sub_000CADF0); with no target it flies along the fighter's facing, where the shot pose points the
// barrel. Only a burst's fan and the super throw's own-gun shot ask for no lock-on and get no pick; a single bullet aims (v191).
static int g_gun_noaim = 0, g_noaim_logged = 0, g_gren_logged = 0;
X86_FUNC(sub_000CADF0) { g_gb = base;
    if (g_gun_noaim) { ctx.eax = 0; ctx.esp += 4u + 0x14u; return; }
    __imp__sub_000CADF0(ctx, base);
}
X86_FUNC(sub_000CCD90) { g_gb = base;
    uint32_t ctrl = ctx.ecx, actor = 0;
    if (g_gunn && gptr(ctrl) && X86_MEM8(ctrl + MUZZLE_AT) == 4 && X86_MEM8(ctrl + MUZZLE_KIND_AT) == 0x15 && gptr(X86_MEM32(ctrl + 0xF4u))) {
        GunState* gs = gun_known(X86_MEM32(ctrl + 0xF4u));
        if (gs && g_burst[gs->entry].grenade > 0) {
            gs->gren_thrown = 1;
            X86_MEM8(ctrl + PICK2) = 1;   // v168: the throw's launch effect is field 95 (none), so the gun's muzzle flash (field 94) stays off the grenade
            if (!g_gren_logged) { g_gren_logged = 1; logs("gun: grenade thrown\r\n"); flush_log(); }
        }
    }
    int gunshot = g_gunn && gptr(ctrl) && (X86_MEM8(ctrl + MUZZLE_AT) == 3 || X86_MEM8(ctrl + MUZZLE_AT) == 5) && X86_MEM8(ctrl + MUZZLE_KIND_AT) == 0x15 && gptr(actor = X86_MEM32(ctrl + 0xF4u)) && gun_known(actor);
    if (gunshot && X86_MEM8(ctrl + MUZZLE_AT) == 5 && !g_prop[gun_known(actor)->entry].ok) gunshot = 0;   // v195: marker 5 is sXe's super throw gun only with a .gunprop, else an ImperfectLab shot from a prop, launched as the game does
    if (!gunshot) { __imp__sub_000CCD90(ctx, base); return; }
    GunState* s = gun_known(actor);
    const GunBurst& b = g_burst[s->entry];
    uint32_t tan_ = anim_of(base, actor), tmo = gptr(tan_) ? X86_MEM32(tan_ + 0x44u) : 0;
    int throwing = b.superthrow && tmo >= 0xA2u && tmo <= 0xA4u;   // the super throw's shot fires whatever the cooldown
    int prop_shot = X86_MEM8(ctrl + MUZZLE_AT) == 5;   // v155: the super throw's own gun (also in its other move) fires whatever the cooldown
    if (!throwing && !prop_shot && b.cooldown > 0.f && burst_cooling(base, s)) { ctx.eax = 0; ctx.esp += 4u + 0x10u; return; }   // a second bullet event of the same shot   // v147: the super throw's own gun fires one bullet and leaves the gun's cooldown and reload alone
    int n = (b.pellets > 1 && !prop_shot) ? b.pellets : 1;
    int px = g_gun_px[s->entry];
    int straight = n > 1 || prop_shot;   // a single bullet aims as the game does (as on GameCube)
    if (straight) X86_MEM32(ctx.esp + 4u) = 0u;
    static int g_propshot_logged = 0;
    if (throwing && !prop_shot && g_propshot_logged < 6) { g_propshot_logged++; logs("gun: super throw shot from the gun's own muzzle (marker "); logn(X86_MEM8(ctrl + MUZZLE_AT)); logs("), pick "); logn(X86_MEM8(ctrl + PICK)); logs("\r\n"); flush_log(); }
    if (prop_shot) {   // v158: the super throw state never reads its clip's pick event (the gun's 86 was left from the last shot), so the prop shot names its own: index 3 = PLAYER field 93
        if (g_propshot_logged < 6) { g_propshot_logged++; logs("gun: own-gun shot (motion "); logn(tmo); logs("), pick was "); logn(X86_MEM8(ctrl + PICK)); logs(", launching field 93\r\n"); flush_log(); }
        X86_MEM8(ctrl + PICK) = 3; X86_MEMF32(ctrl + MAGIC_COST) = 0.f;
        X86_MEM8(ctrl + PICK2) = 0;   // v168: its launch effect is field 94 (Punisher's muzzle flash), at its own muzzle (marker 5)
        // v161: in the super throw the bullet flies off and never reaches the fighter being thrown (roster.log: no damage line after a
        // motion 162 shot), so the shot's health comes off the nearest other fighter here: health - throwshot (not below 1, as the
        // chair kick), the shield no higher than the health left (the HUD draws the shield over the health).
        if (throwing && px >= 0 && g_throwshot[px] > 0.f) {
            float ax = X86_MEMF32(actor + 0xC0u), ay = X86_MEMF32(actor + 0xC4u), az = X86_MEMF32(actor + 0xC8u), best = 64.f; uint32_t vic = 0;
            for (int i = 0; i < 8; i++) { uint32_t e2 = g_ckF[i]; if (!gptr(e2) || e2 == actor || !(X86_MEMF32(e2 + 0x330u) > 1.f) || !(X86_MEMF32(e2 + 0x32Cu) > 1.f)) continue;
                float dx = X86_MEMF32(e2 + 0xC0u) - ax, dy = X86_MEMF32(e2 + 0xC4u) - ay, dz = X86_MEMF32(e2 + 0xC8u) - az, d2 = dx * dx + dy * dy + dz * dz;
                if (d2 < best) { best = d2; vic = e2; } }
            if (vic) {
                float hp = X86_MEMF32(vic + 0x32Cu), sh = X86_MEMF32(vic + 0x33Cu), nh = hp - g_throwshot[px]; if (nh < 1.f) nh = 1.f;
                X86_MEMF32(vic + 0x32Cu) = nh; if (sh > nh) X86_MEMF32(vic + 0x33Cu) = nh;
                logs("gun: super throw shot hits the thrown fighter: health "); gl_logf(hp); logs(" -> "); gl_logf(nh); logs(", shield "); gl_logf(sh); logs(" -> "); gl_logf(X86_MEMF32(vic + 0x33Cu)); logs("\r\n"); flush_log();
            } else { logs("gun: super throw shot - no fighter within 8 m\r\n"); flush_log(); }
        }
    }   // v157: its own projectile (pick 4, field 93) costs nothing beyond the move, as pick 86 does
    uint32_t fw = actor + 160u;   // the facing: row 1 of the actor's matrix (+0x90), which a launch with no target flies along
    float f0[3] = { X86_MEMF32(fw), X86_MEMF32(fw + 4u), X86_MEMF32(fw + 8u) };
    uint8_t keep[16]; for (uint32_t k = 0; k < 16; k++) keep[k] = X86_MEM8(ctrl + PICK + k);
    uint32_t args[4]; for (uint32_t k = 0; k < 4; k++) args[k] = X86_MEM32(ctx.esp + 4u + 4u * k);
    X86Context saved = ctx;
    float half = (float)(n - 1) * 0.5f, rad = b.spread * 0.0174533f;
    // v167 (Alex: the super throw's bullet should go diagonally up, not straight forward): .props "throwshotangle <degrees>" tilts
    // the facing the launch flies along up by that angle for the super throw's own-gun shot (motions 0xA2-0xA4 only)
    if (prop_shot && throwing && px >= 0 && g_throwangle[px] != 0.f) {
        float L = __builtin_sqrtf(f0[0] * f0[0] + f0[1] * f0[1] + f0[2] * f0[2]), h = __builtin_sqrtf(f0[0] * f0[0] + f0[1] * f0[1]);
        float an = g_throwangle[px] * 0.0174533f, an2 = an * an, sa = an * (1.f - an2 / 6.f * (1.f - an2 / 20.f * (1.f - an2 / 42.f * (1.f - an2 / 72.f)))), ca = 1.f - an2 / 2.f * (1.f - an2 / 12.f * (1.f - an2 / 30.f * (1.f - an2 / 56.f)));   // Taylor (no libm in the DLL), good to 1e-5 up to 90 degrees
        if (h > 1e-6f) { X86_MEMF32(fw) = f0[0] / h * ca * L; X86_MEMF32(fw + 4u) = f0[1] / h * ca * L; X86_MEMF32(fw + 8u) = sa * L; }
        static int g_tilt_logged = 0; if (g_tilt_logged < 6) { g_tilt_logged++; logs("gun: super throw shot tilted up "); gl_logf(g_throwangle[px]); logs(" degrees\r\n"); flush_log(); }
    }
    g_gun_noaim = straight;
    for (int i = 0; i < n; i++) {
        if (i) {
            ctx = saved;
            for (uint32_t k = 0; k < 16; k++) X86_MEM8(ctrl + PICK + k) = keep[k];
            X86_MEMF32(ctrl + MAGIC_COST) = 0.f;
            for (uint32_t k = 0; k < 4; k++) X86_MEM32(ctx.esp + 4u + 4u * k) = args[k];
            // pellet i (the first goes straight): its place in the fan, nearest the middle first, with a little rise or dip
            int j = (i + 1) / 2, side = (i & 1) ? 1 : -1;
            float k = half > 0.f ? (float)j / (half + 0.5f) : 0.f, a = side * k * rad, tq = a + a * a * a * (1.f / 3.f);
            float pv = ((i % 3) - 1) * 0.25f * rad;
            // turn the facing about the vertical by a (its tan), then tilt it by pv
            float x = f0[0] - tq * f0[1], y = f0[1] + tq * f0[0], z = f0[2] + pv;
            float l = __builtin_sqrtf(x * x + y * y + z * z), L = __builtin_sqrtf(f0[0] * f0[0] + f0[1] * f0[1] + f0[2] * f0[2]);
            if (l > 1e-6f) { X86_MEMF32(fw) = x * L / l; X86_MEMF32(fw + 4u) = y * L / l; X86_MEMF32(fw + 8u) = z * L / l; }
        }
        __imp__sub_000CCD90(ctx, base);
    }
    g_gun_noaim = 0;
    X86_MEMF32(fw) = f0[0]; X86_MEMF32(fw + 4u) = f0[1]; X86_MEMF32(fw + 8u) = f0[2];
    if (!prop_shot && b.cooldown > 0.f) { s->ready = X86_MEM32(CLOCK) + (uint32_t)(b.cooldown * 1000.f); if (!s->ready) s->ready = 1; }
    if (!prop_shot && b.reload > 0.f) { s->reload_due = 1; s->reload_end = 0; }
    if (g_noaim_logged < 4) { g_noaim_logged++; logs("gun: "); logn((uint32_t)n); logs(n > 1 ? " bullets launched straight out in a fan\r\n" : straight ? " bullet launched straight out (no aim at the opponent)\r\n" : " bullet launched, aimed at the opponent\r\n"); flush_log(); }
}
// GameCube gun_stop: in Stand, Walk and Run a ground shot plays on, so starting, stopping or slowing a run doesn't cut it off.
X86_FUNC(sub_00030B00) { g_gb = base;
    uint32_t actor = ctx.ecx; GunState* s;
    if (g_gunn && (s = gun_known(actor)) && s->ctrl && in_move_state(base, s->ctrl) && ground_shot(base, actor)) { ctx.esp += 8u; return; }
    __imp__sub_00030B00(ctx, base);
}
// GameCube gun_rage: no rage gain while the gun is out of its holster.
X86_FUNC(sub_00045A60) { g_gb = base;
    uint32_t actor = ctx.ecx; GunState* s;
    if (g_gunn && X86_MEMF32(ctx.esp + 4u) > 0.f && (s = gun_known(actor)) && s->progress > 0.f) { ctx.esp += 8u; return; }
    __imp__sub_00045A60(ctx, base);
}
// v198 (GameCube pull.s): in a stretched ranged pickup (controller state 0x22, motions 0x115 WirePull and 0x116 WirePullFly) the hand goes
// out from event 0x23, is on the object at the first of 0x24 and 5, and stays on it as it flies back; what is left of the offset then
// runs out. The forearm and what hangs from it move, but for a bone that isn't in the hand (a club on the back); guns and props are
// posed after. From the pickup's event handler sub_000C3140: target handle ctl+0x444 -> sub_000AB770 (cdecl); a launched object's stamp
// +0x2F8 = clock + 500; the wire is effect field 168 (name sub_000AB660 (actor; id) ret 4), its end set by [vt+0x70] (pos*, 0) ret 8.
// Entity bounds +0x60 (min) and +0x70 (max), copied from the model's by sub_000AB7B0.
X86_EXTERN_FUNC(sub_000AB770);
X86_EXTERN_FUNC(sub_000AB660);
struct PullSlot { uint32_t actor, ms; int flies; float off[3]; };
static PullSlot g_pls[4]; static int g_pull_logged = 0;
static const uint32_t PULL_STATE = 0x22u, PULL_GROUND = 0x115u, PULL_FLY = 0x116u, PULL_WIRE = 168u;
// The object in reach of the hand now and how far along the way out it is (0 to 1), or 0 outside a pickup.
static uint32_t pull_object(X86Context& ctx, uint8_t* base, const PullArm& q, PullSlot& s, uint32_t actor, int* stay, float* out) {
    uint32_t ctl = X86_MEM32(actor + 0x3ECu), an = anim_of(base, actor);
    if (!gptr(ctl) || X86_MEM8(ctl + 0x18u) != PULL_STATE || !gptr(an)) return 0;
    uint32_t clip = X86_MEM32(an + 0x48u), mo = X86_MEM32(an + 0x44u);
    if (!gptr(clip)) return 0;
    int bit = mo == PULL_GROUND ? 1 : mo == PULL_FLY ? 2 : 0;
    if (!(q.motions & bit)) return 0;
    *stay = q.motions & (bit << 2);
    uint32_t n = X86_MEM32(clip + 0x3Cu), ev = X86_MEM32(clip + 0x40u);
    if (!gptr(ev)) return 0;
    float wire = 0.f, touch = 0.f, launch = 0.f; int seen = 0, found = 0;
    for (uint32_t i = 0; i < n && !found; i++, ev += 12u) {
        uint32_t type = X86_MEM16(ev + 4u); float f = X86_MEMF32(ev);
        if (!seen) { if (type == 0x23u) { wire = f; seen = 1; } }
        else if (type == 5u) { launch = f; if (seen == 1) touch = f; found = 1; }
        else if (type == 0x24u && seen == 1) { touch = f; seen = 2; }
    }
    float t = X86_MEMF32(an + 0x30u);
    if (!found || t < wire) return 0;
    uint32_t handle = X86_MEM32(ctl + 0x444u), obj = handle ? gcall(ctx, base, sub_000AB770, 0, 0, &handle, 1) : 0;
    if (!gptr(obj)) return 0;
    if (t < launch) s.flies = 0;
    else if (!s.flies) {
        if ((int32_t)(X86_MEM32(obj + 0x2F8u) - X86_MEM32(CLOCK)) > 0) s.flies = 1;
        else if (t > launch + 2.f) return 0;   // it never left: blown up, or too far for the throw
    }
    *out = t < touch ? (t - wire) / (touch - wire) : 1.f;
    return obj;
}
static void pull_pose(X86Context& ctx, uint8_t* base, uint32_t model, uint32_t actor) {
    int e = props_entry(base, actor); if (e < 0 || g_pull[e].bone <= 0) return;
    const PullArm& q = g_pull[e];
    uint32_t data = X86_MEM32(model), mats = X86_MEM32(model + 0x64u), pos = X86_MEM32(model + 0xB0u), now = X86_MEM32(CLOCK);
    if (!gptr(data) || !gptr(mats) || !gptr(pos)) return;
    uint32_t nb = X86_MEM8(data + 9u), nodes = X86_MEM32(data + 0x80u);
    if ((uint32_t)q.bone >= nb || !gptr(nodes)) return;
    static uint32_t mem = 0; if (!mem) mem = guest_malloc(ctx, base, 32u); if (!mem) return;
    PullSlot* s = 0;
    for (int i = 0; i < 4; i++) if (g_pls[i].actor == actor) s = &g_pls[i];
    if (!s) {
        s = &g_pls[0]; for (int i = 1; i < 4; i++) if (now - g_pls[i].ms > now - s->ms) s = &g_pls[i];
        s->actor = actor; s->ms = now; s->flies = 0; s->off[0] = s->off[1] = s->off[2] = 0.f;
    }
    int stay = q.motions & 12; float way = 0.f;
    uint32_t obj = pull_object(ctx, base, q, *s, actor, &stay, &way);
    if (obj) {
        uint32_t a[4] = { 0x15u, (uint32_t)q.hand, mem, 0u };   // matrix 0: one would pose the model again
        if (gcall(ctx, base, sub_0020A7D0, 0, model, a, 4)) {
            float d[3], l2 = 0.f; for (uint32_t c = 0; c < 3; c++) { d[c] = X86_MEMF32(obj + 0xC0u + 4u * c) - X86_MEMF32(mem + 4u * c); l2 += d[c] * d[c]; }
            float k = 0.f;
            if (l2 > 1e-4f) {   // to the object's side: half its box's shortest edge, at most a meter
                float w = 2.f; for (uint32_t c = 0; c < 3; c++) { float b = X86_MEMF32(obj + 0x70u + 4u * c) - X86_MEMF32(obj + 0x60u + 4u * c); if (b < w) w = b; }
                if (w < 0.f) w = 0.f;
                k = 1.f - 0.5f * w / __builtin_sqrtf(l2); if (k < 0.f) k = 0.f;
                k *= way;
            }
            for (int c = 0; c < 3; c++) s->off[c] = d[c] * k;
            s->ms = now;
            uint32_t id = PULL_WIRE, f[2] = { gcall(ctx, base, sub_000AB660, 0, actor, &id, 1), 0u };
            uint32_t fx = f[0] ? gcall(ctx, base, sub_00213360, 0, actor, f, 2) : 0;
            if (gptr(fx)) { uint32_t p[2] = { obj + 0xC0u, 0u }; gcall(ctx, base, 0, X86_MEM32(X86_MEM32(fx) + 0x70u), fx, p, 2); }
            if (way >= 1.f && g_pull_logged < 4) { g_pull_logged++; logs("pull: hand on the object, "); gl_logf(__builtin_sqrtf(l2)); logs(gptr(fx) ? " m away\r\n" : " m away, no wire\r\n"); flush_log(); }
        }
    } else {
        uint32_t dt = now - s->ms; s->ms = now; s->flies = 0; if (dt > 1000u) dt = 1000u;
        float l2 = s->off[0] * s->off[0] + s->off[1] * s->off[1] + s->off[2] * s->off[2], k = 0.f;
        if (l2 > 1e-4f) { k = 1.f - 0.036f * (float)dt / __builtin_sqrtf(l2); if (k < 0.f) k = 0.f; }
        for (int c = 0; c < 3; c++) s->off[c] *= k;
    }
    if (s->off[0] == 0.f && s->off[1] == 0.f && s->off[2] == 0.f) return;
    uint8_t moves[256];
    for (uint32_t b = 0; b < nb; b++) {
        int8_t parent = (int8_t)X86_MEM8(nodes + 0x30u * b + 0x20u);
        moves[b] = b == (uint32_t)q.bone ? 1 : (stay && (int)b == q.stay) || parent < 0 ? 0 : moves[(uint8_t)parent];
        if (moves[b]) for (uint32_t c = 0; c < 3; c++) { X86_MEMF32(mats + 64u * b + 0x30u + 4u * c) += s->off[c]; X86_MEMF32(pos + 16u * b + 4u * c) += s->off[c]; }
    }
}
static int g_gunpose_logged = 0;
X86_FUNC(sub_0020F7D0) { g_gb = base;
    uint32_t model = ctx.ecx, actor = g_draw_actor;
    // it leaves a model posed already this frame ([model+0x38] = [0x492D1C]) or held (flag 0x400000) as it is
    int posed = !X86_MEM32(model + 0xB8u) || (X86_MEM32(model + 4u) & 0x400000u) || (!X86_MEM32(ctx.esp + 8u) && X86_MEM32(model + 0x38u) == X86_MEM32(0x492D1Cu));
    __imp__sub_0020F7D0(ctx, base);
    if (g_pull_any && !posed && actor && gptr(actor) && X86_MEM32(actor + 0x1CCu) == model) pull_pose(ctx, base, model, actor);
    if (g_gunn && actor && gptr(actor) && X86_MEM32(actor + 0x1CCu) == model) gun_pose(ctx, base, model, actor);
    else if (g_gunn && actor && gptr(actor) && g_gunpose_logged < 4 && X86_MEM8(actor + 212u) == 'p' && X86_MEM8(actor + 213u) == 'l' && X86_MEM8(actor + 214u) == 'r') {
        g_gunpose_logged++; logs("gun: a fighter's model drawn that is not its +0x1CC model, actor "); logn(actor); logs("\r\n"); flush_log();
    }
    if (g_props_any && actor && gptr(actor) && X86_MEM32(actor + 0x1CCu) == model) {   // v192: props of a character with no gun
        int r = props_entry(base, actor), gun = 0;
        for (int g = 0; g < g_gunn && r >= 0; g++) if (g_gun_px[g] == r) gun = 1;
        uint32_t data = X86_MEM32(model), mats = X86_MEM32(model + 0x64u), pos = X86_MEM32(model + 0xB0u);
        if (r >= 0 && !gun && gptr(data) && gptr(mats) && gptr(pos)) props_pose(base, r, actor, data, mats, pos);
    }
    if (g_gren_any && actor && gptr(actor) && X86_MEM32(actor + 0x1CCu) == model) {   // v194
        int r = props_entry(base, actor);
        uint32_t data = X86_MEM32(model), mats = X86_MEM32(model + 0x64u), pos = X86_MEM32(model + 0xB0u);
        if (r >= 0 && gptr(data) && gptr(mats) && gptr(pos)) grenade_pose(base, r, actor, data, mats, pos);
    }
    if (g_shn && actor && gptr(actor) && X86_MEM32(actor + 0x1CCu) == model) shield_pose(base, model, actor);
}

static int g_held_logged = 0;
// A model's draw with an actor's world matrix (actor + 0x90): drawn at the actor's Z size (GameCube z_pose).
X86_FUNC(sub_0020A210) { g_gb = base;
    uint32_t m = X86_MEM32(ctx.esp + 4u);
    g_draw_actor = m >= 0x90u ? m - 0x90u : 0;
    if (g_zmem && m) {
        ZSize* r = 0;
        for (int i = 0; i < 2; i++) if (g_size[i].actor && g_size[i].actor + 0x90u == m) r = &g_size[i];
        float k = 1.f;
        if (r) k = r->now;
        else for (int i = 0; i < 2 && k == 1.f; i++) {
            // an object held by a resized actor is drawn at the hand's matrix, which carries the actor's size: drawn at its own size
            ZSize& q = g_size[i];
            if (!q.actor || q.now == 1.f) continue;
            uint32_t a = q.actor + 0x90u;
            float dx = X86_MEMF32(m + 48u) - X86_MEMF32(a + 48u), dy = X86_MEMF32(m + 52u) - X86_MEMF32(a + 52u), dz = X86_MEMF32(m + 56u) - X86_MEMF32(a + 56u);
            if (dx * dx + dy * dy + dz * dz > 16.f) continue;
            int scaled = 1;
            for (uint32_t row = 0; row < 3 && scaled; row++) {
                float x = X86_MEMF32(m + 16u * row), y = X86_MEMF32(m + 16u * row + 4u), z = X86_MEMF32(m + 16u * row + 8u), l2 = x * x + y * y + z * z, w2 = q.now * q.now;
                scaled = l2 > w2 * 0.96f && l2 < w2 * 1.04f;
            }
            if (scaled) { k = 1.f / q.now; if (!g_held_logged) { g_held_logged = 1; logs("Z button: a held object drawn at its own size\r\n"); flush_log(); } }
        }
        if (k != 1.f) {
            uint32_t to = g_zmem + 2u * 28u + 8u;   // 16-aligned: g_zmem is
            to = (to + 15u) & ~15u;
            for (uint32_t j = 0; j < 16; j++) X86_MEMF32(to + 4u * j) = X86_MEMF32(m + 4u * j) * (j < 12 ? k : 1.f);
            X86_MEM32(ctx.esp + 4u) = to;
        }
    }
    __imp__sub_0020A210(ctx, base);
    g_draw_actor = 0;
}

// Undetected (GameCube ai_resolve_exit on fn_80150200/fn_80461948, ai_enemy_skip on fn_8014F8BC): the computer's brain
// ([actor+0x530]) keeps handles of its target (+0xE4: sub_00081EB0 = fn_80150200, sub_00081ED0), the enemy it chose (+0xCC, from
// sub_00082350 = fn_8014F8BC), and others (+0xD0, +0xD8/DC/E0 in sub_00083690), resolved by sub_000AB770 at the return addresses
// below (found from v12's log of who looks up an undetected actor). Resolved there, an actor in a live Z with "undetected" is
// no target, and the enemy choice skips it (sub_0008D5D0 below).
static const uint32_t TARGET_RET[] = { 0x300D8u,0x3EB63u,0x3EB76u,0x3F9DBu,0x7345Cu,0x7DD35u,0x7DECDu,0x81EC1u,0x81EE3u,0x836C3u,0x855B0u,0x875DDu,0x89606u,0x89AC0u,0x8A721u,0x8B1BBu,0x8B212u,0x8B357u,0x8B5E7u,0x8B6B4u,0x99CDDu,0x9E25Bu,0xB4A0Cu,0xB4E9Du,0xB71E4u,0xB9F01u,0xB9FEBu,0xBA0FAu,0xBA5E2u,0xBA686u,0xBA73Fu,0xBD203u,0xBD317u,0xC1657u,0xC307Fu,0xC64BCu,0xC8AE5u,0xC8B6Cu,0xC8BE9u,0xCBA8Eu,0xCE1DFu,0xCE588u,0xCE5EDu,0xD16BEu,0xD1B77u,0xD40FDu,0xD887Eu,0xD9186u,0x26EA98u };
// v20: only the lookups the game checks for "nobody" (test eax,eax / cmp eax / mov r,eax + test r,r right after) are hidden.
// A second lookup that uses the actor straight away is left alone, else hiding crashes it (v19 crash: 0x890AF, an attack
// state that fetched its target with sub_0006FC40 and used it unchecked). sub_0006FC40 (the actor's target: the brain's,
// else [actor+0x19C]) hides only for the callers below, which check what it returns.
static const uint32_t GETTARGET_CHECKED[] = { 0x7068Bu,0x706A5u,0x72C39u,0x72F52u,0x72FE0u,0x73269u,0x73A16u,0x73A90u,0x73B27u,0x73BB3u,0x73C34u,0x73D66u,0x73F1Bu,0x74103u,0x74126u,0x741ACu,0x74384u,0x75605u,0x75A36u,0x75D46u,0x76122u,0x76217u,0x7629Au,0x763C1u,0x769B2u,0x76A69u,0x76C0Au,0x76F16u,0x772F5u,0x7749Au,0x77E86u,0x78195u,0x782C6u,0x788DDu,0x78CE6u,0x791A4u,0x79990u,0x79ADFu,0x79DF9u,0x7A297u,0x7A43Du,0x7AC1Au,0x7AC65u,0x7B3E6u,0x7E685u,0x7E6FAu,0x7EEE2u,0x7F55Eu,0x7F960u,0x820DAu,0x82B00u,0x83582u,0x83739u,0x85D6Fu,0x8624Bu,0x8647Fu,0x8648Bu,0x864BAu,0x864C6u,0x864FEu,0x866D3u,0x86B4Du,0x8721Bu,0x87280u,0x872C4u,0x8754Au,0x87556u,0x87691u,0x87BE0u,0x87C94u,0x87F1Bu,0x881F9u,0x884D6u,0x888D2u,0x888DEu,0x88995u,0x89032u,0x8903Eu,0x8939Bu,0x89548u,0x89554u,0x89667u,0x89839u,0x898CBu,0x89AD3u,0x8A02Au,0x8A287u,0x8A3BEu,0x8A766u,0x8A8C9u,0x8A9E3u,0x8AA7Au,0x8AD2Bu,0x8AD37u,0x8B9A0u,0x8BDB5u,0x8BDC1u,0x8BFE4u,0x8C39Cu,0x8C484u,0x8C5FCu,0x8C7BCu,0x8C80Cu,0x8CCBCu,0x8D56Eu,0x8D579u,0x8D629u,0x8DA09u,0x8DAC2u,0x8DACEu,0x8DD6Cu,0x8E25Au,0x8E289u,0x8E2F7u,0x8E5DCu,0x8E69Au,0x8EA42u,0x8F019u,0x8F10Du,0x8F119u,0x8F3AEu,0xCCF7Fu,0xCD507u,0xCD8DBu,0xCDC2Cu,0xCE0B3u,0xD024Du,0xD03BDu,0xD03F6u };
static int g_undetected_logged = 0, g_nohide = 0;
static int in_list(const uint32_t* t, int n, uint32_t v) {
    int lo = 0, hi = n - 1;
    while (lo <= hi) { int mid = (lo + hi) / 2; if (t[mid] == v) return 1; if (t[mid] < v) lo = mid + 1; else hi = mid - 1; }
    return 0;
}
X86_FUNC(sub_0006FC40) { g_gb = base;
    uint32_t ret = X86_MEM32(ctx.esp), self = ctx.ecx;
    int was = g_nohide, unchecked = !in_list(GETTARGET_CHECKED, (int)(sizeof(GETTARGET_CHECKED) / 4), ret);
    if (unchecked) g_nohide = 1;
    __imp__sub_0006FC40(ctx, base);
    g_nohide = was;
    // v45: hiding makes the computer drop its target for real (its brain forgets it), and a state that was already running then
    // uses "no target" unchecked (crash at 0x890AF / 0x88C47 in the attack state, 2026-11-12). A caller that does not check gets
    // the actor that was hidden, while it is still in the match.
    if (unchecked && !ctx.eax && g_hid && g_hid != self && seen_now(ctx, base, g_hid)) {
        ctx.eax = g_hid;
        if (g_fallback_logged++ < 2) { logs("Z button: a state with no target left was given the undetected actor\r\n"); flush_log(); }
    }
}
X86_FUNC(sub_000AB770) { g_gb = base;
    uint32_t ret = X86_MEM32(ctx.esp);
    __imp__sub_000AB770(ctx, base);
    if (!g_zn || !ctx.eax || g_nohide) return;
    int hit = in_list(TARGET_RET, (int)(sizeof(TARGET_RET) / 4), ret);
    if (hit && z_live(ctx, base, ctx.eax, 2)) {
        g_hid = ctx.eax;
        ctx.eax = 0;
        if (!g_undetected_logged) { g_undetected_logged = 1; logs("Z button: a target lost track of an undetected actor\r\n"); flush_log(); }
    }
}

// The fade (GameCube fn_801A5B1C): the game sets a player's model alpha around each draw (sub_00097F10) and back to 1 after, which
// undid the Z fade; while a live Z fades the actor, its model never goes above the Z's visibility.
X86_FUNC(sub_00209FA0) { g_gb = base;
    uint32_t m = ctx.ecx;
    if (g_zn && m) for (int i = 0; i < 2; i++) {
        ZSlot* s = &g_slot[i];
        if (!s->actor || !live(ctx, base, *s) || X86_MEM32(s->actor + 0x1CCu) != m) continue;
        float v = g_z[s->entry].visible;
        if (v < 1.f && X86_MEMF32(ctx.esp + 4u) > v) X86_MEMF32(ctx.esp + 4u) = v;
    }
    __imp__sub_00209FA0(ctx, base);
}

// The AI enemy choice (sub_00082350, GameCube fn_8014F8BC) skips a candidate this test passes: an undetected actor is skipped.
X86_FUNC(sub_0008D5D0) { g_gb = base;
    uint32_t cand = X86_MEM32(ctx.esp + 8u);
    __imp__sub_0008D5D0(ctx, base);
    if (g_zn && !ctx.eax && z_live(ctx, base, cand, 2)) {
        g_hid = cand;
        ctx.eax = 1;
        if (!g_undetected_logged) { g_undetected_logged = 1; logs("Z button: the computer skipped an undetected actor\r\n"); flush_log(); }
    }
}


// ---- the laser beam (z_button.laser; GameCube laser.s), v28 ----
// mods\characters\laser.bin (ImperfectLab): u32 count, then entries of 0xA0 bytes (little-endian): f32 range, damage per tick, tick (s),
// beam radius, turn rate (rad/s); u32 damage type, damage flags, hit reaction motion; entity name @0x20, alt @0x40; effect @0x60, alt @0x80.
// While Z holds a laser character's live slot (flag 1024) and it stands, its beam effect plays from its attachment 67/0 level along its
// facing; the stick turns it in place. Each frame a ray finds what the beam hits; every dyngeom of the beam's effect (a length whose
// fraction is 1/8) is drawn level and no longer than that; each tick the character the ray hits and every other character the beam
// passes through take the entry's damage and a hit reaction.
// Xbox: effect find sub_00213360 (actor; name, 0) ret 8 + stop [vt+0xD8]; start sub_00214300 (actor; name, 0xff, 0xff) ret 0xC + play
// [vt+0xE0]; facing sub_0004CFE0 (actor; dir*) ret 4 (+ ground state's wanted direction ctl+0x460); attachment sub_0020A7D0 (model;
// kind, index, out*, matrix*) ret 0x10; ray sub_000440D0 cdecl (origin*, dir*, range, mask, placement*, rigid body [actor+0x198], 0, 0, 0),
// placement 0x40 bytes (+4 distance, +0x30 hit), its entity sub_000407A0 (placement); damage sub_00030510 (victim; attacker, 1, type,
// damage, point*, dir*, flags, 1, 0.f, 0, 0, 0xff, 0xff) ret 0x34 -> st0; reaction [ctl vt+0x94] (motion, point*, 1, 1.f, 0, handle, 0,
// 0) then sub_0003B510 cdecl (victim, attacker, 1). Stick: human input vtable 0x411180 +0x34 = sub_000DADE0 (input; which, dir*) -> st0,
// read from [[input+0xF0] + which*0x30 + 0x18 / +0x20]. Dyngeom (vtable 0x445678): length +0x5C = sub_0023BE30 -> st0; place +0x30,
// length1 +0x1AC, matrix +0x100 (rows of 16), target +0x1EC, +0xF0, direction +0x140. Entity kind byte +0x10 (0, 7 characters).
X86_EXTERN_FUNC(__imp__sub_0023BE30);
X86_EXTERN_FUNC(__imp__sub_000DADE0);
X86_EXTERN_FUNC(sub_00213360);
X86_EXTERN_FUNC(sub_00214300);
X86_EXTERN_FUNC(sub_00037C00);
X86_EXTERN_FUNC(sub_000379F0);      // v78: 0x379F0(a, actor, c, d) ret 16: places the camera behind `actor` (0 = its own +0x1F4) at once      // v76: tSimCamera::Snap (this = the camera; no arguments) = 0x379F0(0, 0, 0, 0): focus (+176) = the followed actor's position, yaw from its facing, position (+912) and look-at (+192) worked out at once
X86_EXTERN_FUNC(sub_0004CFE0);
X86_EXTERN_FUNC(sub_0020A7D0);
X86_EXTERN_FUNC(sub_000440D0);
X86_EXTERN_FUNC(sub_000407A0);
X86_EXTERN_FUNC(sub_00030510);
X86_EXTERN_FUNC(sub_0003B510);
static const uint32_t L_FLAG = 1024u, L_KIND = 67u, L_ON = 1u, L_ALT = 2u, L_ENTRY = 0xA0u;
static uint8_t g_laser[MAX_NEW][0xA0]; static int g_lasern = 0;
static uint32_t g_lmem = 0;   // guest: scratch (origin @0, dir @0x10, placement @0x20, point @0x60, facing @0x70), entries @0x100
struct LaserSlot { uint32_t actor, seen; int entry; uint32_t state; float dist, acc; V3 dir, origin; };
static LaserSlot g_ls[4];
struct LaserName { uint32_t actor; int entry; uint32_t alt; };
static LaserName g_lname[8]; static int g_lname_next = 0;
static uint32_t g_chars[8], g_chars_seen[8];   // characters seen in the logic pass lately (the beam's other victims)
static int g_laser_logged = 0, g_lhit_logged = 0, g_lorigin_logged = 0;
static float lf(int e, int o) { float v; __builtin_memcpy(&v, &g_laser[e][o], 4); return v; }
static uint32_t lu(int e, int o) { uint32_t v; __builtin_memcpy(&v, &g_laser[e][o], 4); return v; }
static uint32_t fbits(float f) { uint32_t v; __builtin_memcpy(&v, &f, 4); return v; }
static void laser_init() {
    char p[700]; path(p, "mods\\characters\\laser.bin");
    void* h = CreateFileA(p, 0x80000000u, 1, 0, 3, 0x80, 0);
    if (h == (void*)~(uintptr_t)0) return;
    static uint8_t buf[4 + MAX_NEW * 0xA0]; uint32_t got = 0;
    ReadFile(h, buf, sizeof(buf), &got, 0); CloseHandle(h);
    if (got < 4) return;
    uint32_t n = (uint32_t)buf[0] | ((uint32_t)buf[1] << 8) | ((uint32_t)buf[2] << 16) | ((uint32_t)buf[3] << 24);
    for (uint32_t i = 0; i < n && i < MAX_NEW && 4u + 0xA0u * (i + 1) <= got; i++) {
        for (int k = 0; k < 0xA0; k++) g_laser[i][k] = buf[4 + 0xA0 * i + k];
        g_laser[i][0x3F] = g_laser[i][0x5F] = g_laser[i][0x7F] = g_laser[i][0x9F] = 0;
        g_lasern++;
        logs("laser: "); logs((const char*)&g_laser[i][0x20]); logs(" effect "); logs((const char*)&g_laser[i][0x60]); logs(" range "); logn((uint32_t)lf((int)i, 0)); logs("\r\n");
    }
}
// guest calls: args pushed last first, a return slot, ecx = this; returns eax (and st0 in *f when asked)
static uint32_t gcall(X86Context& ctx, uint8_t* base, X86Func* fn, uint32_t target, uint32_t self, const uint32_t* a, int n, float* f) {
    X86Context saved = ctx;
    for (int i = n - 1; i >= 0; i--) X86_PUSH32(a[i]);
    X86_PUSH32(0u);
    ctx.ecx = self;
    if (fn) fn(ctx, base); else x86_icall(ctx, base, target);
    uint32_t r = ctx.eax;
    if (f) *f = (float)X87_ST(0);
    ctx = saved;
    return r;
}
// ---- v159: grenade fuse and piercing bullets ----
// A projectile (vtable 0x410840, kind byte +0x10 = 4) keeps its flags at +0x2A0 (PROJECT_FLAGS) and its explosion's name inline at
// +0x2C0. On a hit (sub_000A4930 -> 0xA4818) it explodes (sub_000A3B90(this, 0) ret 4: once, flag 0x400000, spawns the explosion at
// its matrix +0x90) when flag 4 is set, or flag 2 and the thing hit is a fighter, then sub_000ABAC0(this, 0, 0) ret 8 removes it.
// Its timer (entity +0x38) going off in the logic pass (sub_00063EB0 -> sub_00063DC0) explodes it only with flag 1 and a timer set;
// Punisher's grenade (flags 0x10003) never got there. So: each grenade of a character with .props "fuse <ms>" (its explosion named
// exp_<internal>Grenade) is timed from when the logic pass first sees it, and explodes and goes when the fuse runs out.
struct GrFuse { uint32_t obj, id, t0; };   // v194b: id (+0x34) too, as a freed grenade's address comes back for the next
static GrFuse g_gr[16]; static int g_gr_logged = 0;
static int gr_entry(uint8_t* base, uint32_t e) {      // the gun entry whose grenade this projectile is, or -1
    char nm[32]; for (uint32_t i = 0; i < 31; i++) { nm[i] = (char)X86_MEM8(e + 0x2C0u + i); if (!nm[i]) break; } nm[31] = 0;
    if (nm[0] != 'e' || nm[1] != 'x' || nm[2] != 'p' || nm[3] != '_') return -1;
    for (int g = 0; g < g_count; g++) {
        if (!g_fuse[g]) continue;
        const char* in = g_e[g].internal;
        char want[48] = "exp_"; uint32_t k = 4; for (uint32_t i = 0; in[i] && k < 36; i++) want[k++] = in[i];
        const char* tail = "Grenade"; for (uint32_t i = 0; tail[i]; i++) want[k++] = tail[i]; want[k] = 0;
        if (ieq(nm, want)) return g;
    }
    return -1;
}
// v194: the blast takes the projectile's turn, and a tumbling grenade's can point it into the floor
static void gr_upright(uint8_t* base, uint32_t e) {
    for (uint32_t r = 0; r < 3; r++) for (uint32_t c = 0; c < 3; c++) X86_MEMF32(e + 0x90u + 16u * r + 4u * c) = r == c ? 1.f : 0.f;
}
static void gr_tick(X86Context& ctx, uint8_t* base, uint32_t e) {
    if ((!g_props_any && !g_gren_any) || !gptr(e) || X86_MEM8(e + 0x10u) != 4u) return;
    if ((X86_MEM32(e + 0x3Cu) & 0x1000000u) || (X86_MEM32(e + 0x2A0u) & 0x400000u)) return;
    int g = gr_entry(base, e); if (g < 0) return;
    uint32_t now = X86_MEM32(CLOCK); int k = -1, freeK = -1;
    uint32_t id = X86_MEM32(e + 0x34u);
    for (int i = 0; i < 16; i++) { if (g_gr[i].obj == e && g_gr[i].id == id) k = i; else if (freeK < 0 && (!g_gr[i].obj || g_gr[i].obj == e || now - g_gr[i].t0 > 60000u)) freeK = i; }
    if (k < 0) { if (freeK < 0) return; k = freeK; g_gr[k].obj = e; g_gr[k].id = id; g_gr[k].t0 = now; if (g_gr_logged < 8) { g_gr_logged++; logs("fuse: grenade "); logx(e); logs(" lit\r\n"); flush_log(); } return; }
    if (now - g_gr[k].t0 < (uint32_t)g_fuse[g]) return;
    g_gr[k].obj = 0;
    uint32_t a1[1] = { 0u }, a2[2] = { 0u, 0u };
    gr_upright(base, e);
    gcall(ctx, base, 0, 0xA3B90u, e, a1, 1);
    gcall(ctx, base, 0, 0xABAC0u, e, a2, 2);
    if (g_gr_logged < 16) { g_gr_logged++; logs("fuse: grenade "); logx(e); logs(" went off on its fuse\r\n"); flush_log(); }
}
// Damage (sub_00030510, victim in ecx; attacker, 1, type, damage, point, dir, flags, 1, 0.f, 0, 0, 0xff, 0xff, ret 0x34 -> st0): for a
// fighter the health (+0x32C) loses damage x 0.3 (GLOBALS 3) and the shield (+0x33C) the damage, anything past the shield going to
// health too (xbe 0x3075A). A projectile named in a .props "pierce" (its name inline at +212, as an actor's) hits with the shield
// held at 0 and the damage / 1.3, so the health loses the damage and the shield is left as it was.
X86_EXTERN_FUNC(__imp__sub_00030510);
static int g_dmg_logged = 0;
X86_FUNC(sub_00030510) { g_gb = base;
    uint32_t v = ctx.ecx, att = X86_MEM32(ctx.esp + 4u);
    int pierce = 0, shot = 0; char an[32]; an[0] = 0;
    if ((g_gunn || g_pierce_any) && gptr(v) && X86_MEM8(v + 0x10u) == 7u && gptr(att) && X86_MEM8(att + 0x10u) == 4u) {
        shot = 1;
        for (uint32_t i = 0; i < 31; i++) { an[i] = (char)X86_MEM8(att + 212u + i); if (!an[i]) break; } an[31] = 0;
        for (int g = 0; g < g_count; g++) for (int q = 0; q < g_piercen[g]; q++) if (ieq(an, g_pierce[g][q])) pierce = 1;
    }
    if (!shot) { __imp__sub_00030510(ctx, base); return; }
    for (uint32_t i = 0; an[i]; i++) if (an[i] < 32 || an[i] > 126) { an[i] = 0; break; }
    float hp0 = X86_MEMF32(v + 0x32Cu), sh0 = X86_MEMF32(v + 0x33Cu), dmg = X86_MEMF32(ctx.esp + 0x10u);
    if (pierce) { X86_MEMF32(v + 0x33Cu) = 0.f; X86_MEMF32(ctx.esp + 0x10u) = dmg / 1.3f; }
    __imp__sub_00030510(ctx, base);
    if (pierce) {   // v160: the shield never sits above the health (the HUD draws the shield over the health, so a piercing hit left the bar full)
        float hp1 = X86_MEMF32(v + 0x32Cu), cap = hp1 > 0.f ? hp1 : 0.f;
        X86_MEMF32(v + 0x33Cu) = sh0 < cap ? sh0 : cap;
    }
    if (g_dmg_logged < 24) { g_dmg_logged++; logs("damage: "); logs(an); logs(pierce ? " (pierce)" : ""); logs(" dmg "); gl_logf(dmg); logs(" health "); gl_logf(hp0); logs(" -> "); gl_logf(X86_MEMF32(v + 0x32Cu)); logs(", shield "); gl_logf(sh0); logs(" -> "); gl_logf(X86_MEMF32(v + 0x33Cu)); logs("\r\n"); flush_log(); }
}
static int laser_entry(uint8_t* base, uint32_t actor, uint32_t* alt) {
    for (int i = 0; i < 8; i++) if (g_lname[i].actor == actor) { *alt = g_lname[i].alt; return g_lname[i].entry; }
    int c = -1; *alt = 0;
    for (uint32_t o = 0; o < 0x800u; o += 4) {
        if (X86_MEM8(actor + o) != 'p' || X86_MEM8(actor + o + 1) != 'l' || X86_MEM8(actor + o + 2) != 'r' || X86_MEM8(actor + o + 3) != '_') continue;
        char t[40]; int n = 0;
        for (; n < 32; n++) { t[n] = (char)X86_MEM8(actor + o + (uint32_t)n); if (!t[n]) break; }
        t[31] = 0;
        for (int e = 0; e < g_lasern && c < 0; e++) {
            if (ieq(t, (const char*)&g_laser[e][0x20])) c = e;
            else if (ieq(t, (const char*)&g_laser[e][0x40])) { c = e; *alt = L_ALT; }
        }
        break;
    }
    LaserName& L = g_lname[g_lname_next++ & 7]; L.actor = actor; L.entry = c; L.alt = *alt;
    if (c >= 0) { logs("laser: actor "); logn(actor); logs(" fires "); logs((const char*)&g_laser[c][0x20]); logs("'s beam\r\n"); flush_log(); }
    return c;
}
static LaserSlot* laser_slot(uint8_t* base, uint32_t actor) {
    uint32_t now = X86_MEM32(CLOCK); LaserSlot* free_ = 0;
    for (int i = 0; i < 4; i++) {
        if (g_ls[i].actor == actor) { g_ls[i].seen = now; return &g_ls[i]; }
        if (!free_ && (!g_ls[i].actor || now - g_ls[i].seen > 1000u)) free_ = &g_ls[i];
    }
    uint32_t alt; int e = laser_entry(base, actor, &alt);
    if (e < 0 || !free_) return 0;
    free_->actor = actor; free_->seen = now; free_->entry = e; free_->state = alt; free_->dist = lf(e, 0); free_->acc = 0.f;
    return free_;
}
static uint32_t l_effect(int e, uint32_t state) { return g_lmem + 0x100u + L_ENTRY * (uint32_t)e + ((state & L_ALT) ? 0x80u : 0x60u); }
static void see_char(uint8_t* base, uint32_t a) {
    uint32_t now = X86_MEM32(CLOCK); int k = -1;
    for (int i = 0; i < 8; i++) if (g_chars[i] == a) k = i;
    if (k < 0) for (int i = 0; i < 8 && k < 0; i++) if (!g_chars[i] || now - g_chars_seen[i] > 1000u) k = i;
    if (k >= 0) { g_chars[k] = a; g_chars_seen[k] = now; }
}
static V3 gv3(uint8_t* base, uint32_t a) { return v3(X86_MEMF32(a), X86_MEMF32(a + 4u), X86_MEMF32(a + 8u)); }
static void pv3(uint8_t* base, uint32_t a, V3 v) { X86_MEMF32(a) = v.x; X86_MEMF32(a + 4u) = v.y; X86_MEMF32(a + 8u) = v.z; }
// One tick on character v at the point, as a melee hit, then its hit reaction; none when it's knocked out, or blocking and facing the beam.
static void l_hurt(X86Context& ctx, uint8_t* base, LaserSlot* s, uint32_t v, V3 point) {
    int e = s->entry;
    if (X86_MEM32(v + 0x314u) & 0x100u) return;
    uint32_t vc = X86_MEM32(v + 0x3ECu);
    if (gptr(vc) && (X86_MEM32(vc + 0x28u) & 0x100u) && -(X86_MEMF32(v + 0xA0u) * s->dir.x + X86_MEMF32(v + 0xA4u) * s->dir.y) >= 0.3f) return;
    uint32_t pt = g_lmem + 0x60u, dir = g_lmem + 0x10u;
    pv3(base, pt, point); pv3(base, dir, s->dir);
    uint32_t a[13] = { s->actor, 1u, lu(e, 0x14), fbits(lf(e, 4)), pt, dir, lu(e, 0x18), 1u, 0u, 0u, 0u, 0xFFu, 0xFFu };
    float done = 0.f;
    gcall(ctx, base, sub_00030510, 0, v, a, 13, &done);
    if (g_lhit_logged < 6) { g_lhit_logged++; logs("laser: hit actor "); logn(v); logs(done > 0.f ? " (damaged)\r\n" : " (no damage)\r\n"); flush_log(); }
    if (!(done > 0.f) || (X86_MEM32(v + 0x314u) & 0x100u) || !gptr(vc = X86_MEM32(v + 0x3ECu))) return;
    uint32_t r[8] = { lu(e, 0x1C), pt, 1u, 0x3F800000u, 0u, X86_MEM32(s->actor + 0x34u), 0u, 0u };
    gcall(ctx, base, 0, X86_MEM32(X86_MEM32(vc) + 0x94u), vc, r, 8);
    uint32_t h[3] = { v, s->actor, 1u };
    gcall(ctx, base, sub_0003B510, 0, 0, h, 3);
}
static void laser_tick(X86Context& ctx, uint8_t* base, uint32_t actor) {
    if (!gptr(actor)) return;
    uint8_t kind = X86_MEM8(actor + 0x10u);
    if (kind != 0 && kind != 7) return;
    uint32_t ctl = X86_MEM32(actor + 0x3ECu);
    if (!gptr(ctl)) return;
    see_char(base, actor);
    health_tick(ctx, base, actor);
    air_tick(ctx, base, actor);
    shield_tick(ctx, base, actor);
    if (!g_lasern) return;
    LaserSlot* s = laser_slot(base, actor);
    if (!s) return;
    if (!g_lmem) {
        g_lmem = guest_malloc(ctx, base, 0x110u + L_ENTRY * (uint32_t)g_lasern);
        if (!g_lmem) return;
        g_lmem = (g_lmem + 15u) & ~15u;
        for (int e = 0; e < g_lasern; e++) for (uint32_t k = 0; k < L_ENTRY; k++) X86_MEM8(g_lmem + 0x100u + L_ENTRY * (uint32_t)e + k) = g_laser[e][k];
    }
    int e = s->entry;
    int on = g_zn && z_live(ctx, base, actor, L_FLAG) && !(X86_MEM32(actor + 0x314u) & 0x100u) && X86_MEM8(ctl + 0x18u) == ST_STAND;
    if (!on) {
        if (!(s->state & L_ON)) return;
        s->state &= ~L_ON;
        uint32_t a[2] = { l_effect(e, s->state), 0u };
        uint32_t fx = gcall(ctx, base, sub_00213360, 0, actor, a, 2);
        if (gptr(fx)) gcall(ctx, base, 0, X86_MEM32(X86_MEM32(fx) + 0xD8u), fx, 0, 0);
        return;
    }
    float dt = X86_MEMF32(DT);
    // the stick turns the character toward it, at most the entry's turn rate (a human's input; the computer aims as it will)
    uint32_t in = X86_MEM32(ctl + 0x1C4u), sticks = gptr(in) && X86_MEM32(in) == 0x411180u ? X86_MEM32(in + 0xF0u) : 0;
    if (gptr(sticks) && X86_MEMF32(sticks + 0x18u) > 0.2f) {
        V3 st, f;
        if (vunit(&st, v3(X86_MEMF32(sticks + 0x20u), X86_MEMF32(sticks + 0x24u), 0.f)) > 1e-12f &&
            vunit(&f, v3(X86_MEMF32(actor + 0xA0u), X86_MEMF32(actor + 0xA4u), 0.f)) > 1e-12f) {
            float step = dt * lf(e, 0x10); if (step > 0.5f) step = 0.5f;
            float dot = f.x * st.x + f.y * st.y, cross = f.x * st.y - f.y * st.x, c = 1.f - step * step * 0.5f;
            V3 to = st;
            if (dot < c) { float sn = cross < 0.f ? -step : step; vunit(&to, v3(f.x * c - f.y * sn, f.x * sn + f.y * c, 0.f)); }
            pv3(base, g_lmem + 0x70u, to);
            uint32_t a[1] = { g_lmem + 0x70u };
            gcall(ctx, base, sub_0004CFE0, 0, actor, a, 1);
            pv3(base, ctl + 0x460u, to);
        }
    }
    // the beam's origin, direction and length: a ray from attachment 67/0 (or 1.2 above the feet) along the facing, level
    uint32_t model = X86_MEM32(actor + 0x1CCu), found = 0;
    if (gptr(model)) { uint32_t a[4] = { L_KIND, 0u, g_lmem, actor + 0x90u }; found = gcall(ctx, base, sub_0020A7D0, 0, model, a, 4); }
    if (found) s->origin = gv3(base, g_lmem);
    else s->origin = v3(X86_MEMF32(actor + 0xC0u), X86_MEMF32(actor + 0xC4u), X86_MEMF32(actor + 0xC8u) + 1.2f);
    if (g_lorigin_logged < 2) { g_lorigin_logged++; logs(found ? "laser: beam from attachment 67\r\n" : "laser: no attachment 67, beam from 1.2 above the feet\r\n"); flush_log(); }
    vunit(&s->dir, v3(X86_MEMF32(actor + 0xA0u), X86_MEMF32(actor + 0xA4u), 0.f));
    pv3(base, g_lmem, s->origin); pv3(base, g_lmem + 0x10u, s->dir);
    uint32_t pl = g_lmem + 0x20u;
    for (uint32_t k = 0; k < 0x40u; k += 4) X86_MEM32(pl + k) = 0;
    X86_MEM32(pl + 0x1Cu) = 0x3F800000u; X86_MEM32(pl + 0x2Cu) = 0x3F800000u;
    float range = lf(e, 0);
    uint32_t ra[9] = { g_lmem, g_lmem + 0x10u, fbits(range), 0x2000u, pl, X86_MEM32(actor + 0x198u), 0u, 0u, 0u };
    uint32_t hit = gcall(ctx, base, sub_000440D0, 0, 0, ra, 9), victim = 0;
    s->dist = range;
    if (hit) {
        float d = X86_MEMF32(pl + 4u); if (!(d >= 0.f)) d = 0.f;
        if (d < range) s->dist = d;
        victim = gcall(ctx, base, sub_000407A0, 0, pl, 0, 0);
    }
    // the effect starts once the beam is known
    if (!(s->state & L_ON)) {
        s->state |= L_ON; s->acc = lf(e, 8);
        uint32_t a[3] = { l_effect(e, s->state), 0xFFu, 0xFFu };
        uint32_t fx = gcall(ctx, base, sub_00214300, 0, actor, a, 3);
        if (gptr(fx)) gcall(ctx, base, 0, X86_MEM32(X86_MEM32(fx) + 0xE0u), fx, 0, 0);
        if (g_laser_logged < 4) { g_laser_logged++; logs(gptr(fx) ? "laser: beam on\r\n" : "laser: beam on, but its effect did not start\r\n"); flush_log(); }
    }
    // a tick every entry tick seconds: what the ray hits, then every other character the beam passes through
    float tick = lf(e, 8);
    s->acc += dt;
    if (s->acc < tick) return;
    s->acc -= tick; if (s->acc >= tick) s->acc = 0.f;
    if (gptr(victim)) {
        uint8_t k = X86_MEM8(victim + 0x10u);
        if ((k == 0 || k == 7) && victim != actor) l_hurt(ctx, base, s, victim, vmad(s->origin, s->dist, s->dir));
        else victim = 0;
    } else victim = 0;
    float R = lf(e, 0xC); uint32_t now = X86_MEM32(CLOCK);
    for (int i = 0; i < 8; i++) {
        uint32_t v = g_chars[i];
        if (!v || v == actor || v == victim || now - g_chars_seen[i] > 500u) continue;
        float rx = X86_MEMF32(v + 0xC0u) - s->origin.x, ry = X86_MEMF32(v + 0xC4u) - s->origin.y;
        float t = rx * s->dir.x + ry * s->dir.y;
        if (t < 0.f) t = 0.f;
        if (t > s->dist) t = s->dist;
        rx -= s->dir.x * t; ry -= s->dir.y * t;
        float w = X86_MEMF32(v + 0x54u) + R;
        if (rx * rx + ry * ry > w * w) continue;
        float z = X86_MEMF32(v + 0xC8u);
        if (s->origin.z < z - R || s->origin.z > z + X86_MEMF32(v + 0x5Cu) + R) continue;
        l_hurt(ctx, base, s, v, vmad(s->origin, t, s->dir));
    }
}
// A laser character standing, walking or running while Z holds its slot gets no stick strength, so it stops and stays (GameCube laser_move).
X86_FUNC(sub_000DADE0) { g_gb = base;
    uint32_t in = ctx.ecx, which = X86_MEM32(ctx.esp + 4u);
    __imp__sub_000DADE0(ctx, base);
    if (!g_lasern || which != 0u || !g_zn) return;
    uint32_t owner = X86_MEM32(in + 0x5C4u), actor = gptr(owner) ? X86_MEM32(owner + 0xF4u) : 0;
    if (!gptr(actor)) return;
    int k = -1; for (int i = 0; i < 4; i++) if (g_ls[i].actor == actor) k = i;
    if (k < 0 || !z_live(ctx, base, actor, L_FLAG)) return;
    uint8_t st = X86_MEM8(owner + 0x18u);
    if (st >= ST_STAND && st <= ST_RUN) X87_ST(0) = 0.0;
}
// The dyngeom length (GameCube laser_length): a dyngeom of a laser (a length1 whose fraction is 1/8) near a playing beam's origin is turned
// level along the beam and drawn no longer than it.
X86_FUNC(sub_0023BE30) { g_gb = base;
    uint32_t g = ctx.ecx;
    __imp__sub_0023BE30(ctx, base);
    if (!g_lasern) return;
    float f = X86_MEMF32(g + 0x1ACu);
    if (!(f >= 1.f) || f > 100000.f) return;
    float fr = f - (float)(int)f - 0.125f;
    if (fr < 0.f) fr = -fr;
    if (fr >= 0.004f) return;
    V3 p = gv3(base, g + 0x30u);
    for (int i = 0; i < 4; i++) {
        LaserSlot* s = &g_ls[i];
        if (!s->actor || !(s->state & L_ON)) continue;
        V3 d = vsub(p, s->origin);
        if (vdot(d, d) >= 1.f) continue;
        X86_MEM32(g + 0x1ECu) = 0; X86_MEM32(g + 0xF0u) = 0;
        pv3(base, g + 0x140u, v3(s->dir.x, s->dir.y, 0.f));
        pv3(base, g + 0x100u, v3(s->dir.y, -s->dir.x, 0.f));
        pv3(base, g + 0x110u, v3(s->dir.x, s->dir.y, 0.f));
        pv3(base, g + 0x120u, v3(0.f, 0.f, 1.f));
        if (X87_ST(0) > (double)s->dist) X87_ST(0) = s->dist;
        return;
    }
}


// ---- impersonation (z_button.impersonate; GameCube impersonate.s), v29: the moves ----
// While Z holds a live slot with flag MOVES (2048), the player takes on the other player's moves, switching only while it stands,
// walks or runs (or a cutscene plays): the motion set (actor+0x1D0, a reference taken: count at +0, released by sub_00094040), every
// tuning field but the stats ones (a private copy of the tuning table at actor+0x184: 251 PLAYER fields of 36 bytes, value pointers
// at +8 + variant*4, the variant actor+0x188), and the ability bits of actor+0x318 (0x24102083). An opponent who impersonates too
// gives their saved values. Only within a body class (actor+0x210) for now: across classes the clips would need renumbering onto the
// player's bones (impersonate.s's track/clip hooks). Everything is undone on release and before either actor is released (sub_0009F2A0).
X86_EXTERN_FUNC(__imp__sub_0009F2A0);
X86_EXTERN_FUNC(sub_00094040);
static const uint32_t I_MOVES = 2048u, I_MODEL = 4096u, I_STATS = 8192u, I_ALL = I_MOVES | I_MODEL | I_STATS;
static const uint32_t I_ON_MOVES = 1u, I_ABIL = 0x24102083u, I_FIELDS = 251u, I_REC = 36u, I_HEAD = 0x80u, I_FRESH = 250u;
static const uint8_t I_STATBITS[32] = { 0, 0, 192, 215, 61, 58, 0, 0, 0, 0, 0, 0, 0, 1, 0, 0, 192, 7, 0, 96, 0, 0, 0, 40, 17, 0, 0, 2, 126, 0, 32, 0 };
struct HSlot { uint32_t actor, model; int entry, block; };
static HSlot g_hs[4];
struct ImpRec { uint32_t actor, opp, stamp, on, set, oppset, abil, tun, mem; int map; };
static ImpRec g_imp[2]; static uint32_t g_impmem = 0;
static const uint8_t* g_impmaps = 0;   // impersonate.bin: throw-state bitmap[48], clip maps[3][3][88]
static int g_imp_logged = 0, g_imp_class_logged = 0;
static ImpRec* imp_find(uint32_t a) { for (int i = 0; i < 2; i++) if (a && g_imp[i].actor == a) return &g_imp[i]; return 0; }
static uint32_t orig318(uint8_t* base, uint32_t a) {
    uint32_t v = X86_MEM32(a + 0x318u); ImpRec* r = imp_find(a);
    if (r && (r->on & I_ON_MOVES)) v = (v & ~I_ABIL) | r->abil;
    return v;
}
static void cross_sets(uint8_t* base, ImpRec* r);
static void moves_off(X86Context& ctx, uint8_t* base, ImpRec* r) {
    uint32_t a = r->actor;
    r->on &= ~I_ON_MOVES; r->map = -1;
    if (X86_MEM32(a + 0x1D0u) == r->oppset) X86_MEM32(a + 0x1D0u) = r->set;
    if (gptr(r->oppset)) gcall(ctx, base, sub_00094040, 0, r->oppset, 0, 0);
    X86_MEM32(a + 0x318u) = (X86_MEM32(a + 0x318u) & ~I_ABIL) | r->abil;
    if (r->mem && X86_MEM32(a + 0x184u) == r->mem) X86_MEM32(a + 0x184u) = r->tun;
    logs("impersonation: moves given back\r\n"); flush_log();
}
static void moves_on(X86Context& ctx, uint8_t* base, ImpRec* r) {
    uint32_t a = r->actor, o = r->opp; ImpRec* ro = imp_find(o);
    int theirs = ro && (ro->on & I_ON_MOVES);
    uint32_t so = theirs ? ro->set : X86_MEM32(o + 0x1D0u);
    if (!gptr(so) || so == X86_MEM32(a + 0x1D0u)) return;
    uint32_t ca = X86_MEM32(a + 0x210u), co = X86_MEM32(o + 0x210u);
    if (ca > 2u) ca = 0; if (co > 2u) co = 0;
    r->map = -1;
    if (ca != co) {
        if (!g_impmaps) {
            if (g_imp_class_logged < 4) { g_imp_class_logged++; logs("impersonation: the opponent has another body class and mods\\characters\\impersonate.bin is missing\r\n"); flush_log(); }
            return;
        }
        r->map = (int)(co * 3u + ca);
    }
    uint32_t tp = X86_MEM32(a + 0x184u), to = theirs ? ro->tun : X86_MEM32(o + 0x184u);
    if (!gptr(tp) || !gptr(to) || !r->mem) return;
    // the tuning copy: the opponent's fields, the stats ones the player's own; the player's variant asks the opponent's
    // (theirs when they wear costume 2, else the player's, costume 2 as 0)
    uint32_t vp = X86_MEM32(a + 0x188u), vo = X86_MEM32(o + 0x188u), m = r->mem, arr = m + I_HEAD;
    uint32_t sl = vo == 5u ? 5u : (vp == 5u ? 0u : vp);
    if (vp > 8u || sl > 8u) return;
    for (uint32_t k = 0; k < I_HEAD; k += 4) X86_MEM32(m + k) = X86_MEM32(to + k);
    X86_MEM32(m + 0x24u) = arr;
    uint32_t ap = X86_MEM32(tp + 0x24u), ao = X86_MEM32(to + 0x24u);
    for (uint32_t f = 0; f < I_FIELDS; f++) {
        int stat = (I_STATBITS[f >> 3] >> (f & 7)) & 1;
        uint32_t src = (stat ? ap : ao) + f * I_REC, dst = arr + f * I_REC;
        for (uint32_t k = 0; k < I_REC; k += 4) X86_MEM32(dst + k) = X86_MEM32(src + k);
        if (!stat) X86_MEM32(dst + 8u + vp * 4u) = X86_MEM32(ao + f * I_REC + 8u + sl * 4u);
    }
    r->tun = tp; X86_MEM32(a + 0x184u) = m;
    r->set = X86_MEM32(a + 0x1D0u); r->oppset = so;
    X86_MEM32(so) = X86_MEM32(so) + 1u;
    X86_MEM32(a + 0x1D0u) = so;
    r->abil = X86_MEM32(a + 0x318u) & I_ABIL;
    X86_MEM32(a + 0x318u) = (X86_MEM32(a + 0x318u) & ~I_ABIL) | (orig318(base, o) & I_ABIL);
    r->on |= I_ON_MOVES;
    if (r->map >= 0) { cross_sets(base, r); if (g_imp_logged < 6) { logs("impersonation: across body classes (map "); logn((uint32_t)r->map); logs(")\r\n"); } }
    if (g_imp_logged < 6) { g_imp_logged++; logs("impersonation: moves taken from actor "); logn(o); logs("\r\n"); flush_log(); }
}
static void imp_restore(X86Context& ctx, uint8_t* base, ImpRec* r) {
    if (r->on & I_ON_MOVES) moves_off(ctx, base, r);
    r->on = 0; r->actor = 0;
}
static void imp_frame(X86Context& ctx, uint8_t* base, uint32_t input) {
    uint32_t owner = X86_MEM32(input + 0x5C4u), a = gptr(owner) ? X86_MEM32(owner + 0xF4u) : 0;
    if (!gptr(a)) return;
    ZSlot* zs = z_live(ctx, base, a, I_ALL);
    uint32_t want = zs ? (g_z[zs->entry].flags & I_MOVES) : 0, now = X86_MEM32(CLOCK);
    ImpRec* r = imp_find(a);
    if (!r) {
        if (!want) return;
        for (int i = 0; i < 2 && !r; i++) if (!g_imp[i].actor || now - g_imp[i].stamp >= I_FRESH) r = &g_imp[i];
        if (!r) return;
        if (r->actor) imp_restore(ctx, base, r);
        uint32_t o = 0;
        for (int i = 0; i < 8 && !o; i++) if (g_chars[i] && g_chars[i] != a && now - g_chars_seen[i] < 500u) o = g_chars[i];
        if (!o) return;
        if (!g_impmem) { g_impmem = guest_malloc(ctx, base, 2u * (I_HEAD + I_FIELDS * I_REC) + 16u); if (g_impmem) g_impmem = (g_impmem + 15u) & ~15u; }
        r->actor = a; r->opp = o; r->on = 0; r->map = -1; r->mem = g_impmem ? g_impmem + (uint32_t)(r - g_imp) * (I_HEAD + I_FIELDS * I_REC) : 0;
    }
    r->stamp = now;
    uint32_t st = (uint32_t)X86_MEM8(owner + 0x18u) - 2u;
    if (X86_MEM32(CUT_STARTED) > X86_MEM32(CUT_FINISHED)) st = 0;
    if (want) { if (!(r->on & I_ON_MOVES) && st <= 2u) moves_on(ctx, base, r); }
    else if ((r->on & I_ON_MOVES) && st <= 2u) moves_off(ctx, base, r);
    if (!r->on && !want) r->actor = 0;
}
// An actor's release (GameCube fn_80097614): any impersonation by or of it is undone first.
X86_FUNC(sub_0009F2A0) { g_gb = base;
    uint32_t a = ctx.ecx;
    shield_release(a);
    for (int i = 0; i < 2; i++) if (g_imp[i].actor && (g_imp[i].actor == a || g_imp[i].opp == a)) imp_restore(ctx, base, &g_imp[i]);
    for (int i = 0; i < 8; i++) if (g_chars[i] == a) g_chars[i] = 0;
    for (int i = 0; i < 4; i++) if (g_ls[i].actor == a) g_ls[i].actor = 0;
    for (int i = 0; i < 8; i++) if (g_lname[i].actor == a) g_lname[i].actor = 0;
    for (int i = 0; i < 4; i++) if (g_hs[i].actor == a) g_hs[i].actor = 0;
    __imp__sub_0009F2A0(ctx, base);
}


// ---- damage (health) stages (model.damage_stages; GameCube health.s), v29 ----
// mods\characters\health.bin (ImperfectLab): u32 count, then entries of 0x50 bytes (little-endian): f32 health fractions[3] (falling;
// -1 unused), u8 block of the untouched copies, u8 block of the Z twins (0xff without), u8 blocks, pad; entity name @0x10, alt @0x30.
// The model's parts are blocks of n: [materials, (Z twins), untouched copies, stage 1, 2, 3]. Each frame a character shows Z's block while
// Z holds its costume, else the deepest stage whose fraction its health (actor+0x32C over max +0x330) is at or below, else the copies:
// each material (part j) takes the texture (+0x18) of part j + block * n.
static uint8_t g_health[MAX_NEW][0x50]; static int g_healthn = 0;
static int g_hs_next = 0, g_health_logged = 0;
static void health_init() {
    char p[700]; path(p, "mods\\characters\\health.bin");
    void* h = CreateFileA(p, 0x80000000u, 1, 0, 3, 0x80, 0);
    if (h == (void*)~(uintptr_t)0) return;
    static uint8_t buf[4 + MAX_NEW * 0x50]; uint32_t got = 0;
    ReadFile(h, buf, sizeof(buf), &got, 0); CloseHandle(h);
    if (got < 4) return;
    uint32_t n = (uint32_t)buf[0] | ((uint32_t)buf[1] << 8) | ((uint32_t)buf[2] << 16) | ((uint32_t)buf[3] << 24);
    for (uint32_t i = 0; i < n && i < MAX_NEW && 4u + 0x50u * (i + 1) <= got; i++) {
        for (int k = 0; k < 0x50; k++) g_health[i][k] = buf[4 + 0x50 * i + k];
        g_health[i][0x2F] = g_health[i][0x4F] = 0;
        g_healthn++;
        logs("damage stages: "); logs((const char*)&g_health[i][0x10]); logs(", "); logn(g_health[i][0xE]); logs(" blocks\r\n");
    }
}
static int health_entry(uint8_t* base, uint32_t actor) {
    for (uint32_t o = 0; o < 0x800u; o += 4) {
        if (X86_MEM8(actor + o) != 'p' || X86_MEM8(actor + o + 1) != 'l' || X86_MEM8(actor + o + 2) != 'r' || X86_MEM8(actor + o + 3) != '_') continue;
        char t[40]; int n = 0;
        for (; n < 32; n++) { t[n] = (char)X86_MEM8(actor + o + (uint32_t)n); if (!t[n]) break; }
        t[31] = 0;
        for (int e = 0; e < g_healthn; e++) if (ieq(t, (const char*)&g_health[e][0x10]) || ieq(t, (const char*)&g_health[e][0x30])) return e;
        return -1;
    }
    return -1;
}
static void health_tick(X86Context& ctx, uint8_t* base, uint32_t actor) {
    if (!g_healthn) return;
    uint32_t model = X86_MEM32(actor + 0x1CCu);
    HSlot* h = 0;
    for (int i = 0; i < 4; i++) if (g_hs[i].actor == actor) h = &g_hs[i];
    if (!h) { h = &g_hs[g_hs_next++ & 3]; h->actor = actor; h->model = 0; h->entry = health_entry(base, actor); h->block = -1; }
    if (h->entry < 0 || !gptr(model)) return;
    if (h->model != model) { h->model = model; h->block = -1; }
    const uint8_t* e = g_health[h->entry];
    int b = e[0xC];
    if (e[0xD] != 0xFF && g_zn && z_live(ctx, base, actor, 8u | 512u)) b = e[0xD];
    else {
        float hp = X86_MEMF32(actor + 0x32Cu), mx = X86_MEMF32(actor + 0x330u);
        if (mx > 0.f) for (int i = 0; i < 3; i++) { float f; __builtin_memcpy(&f, e + 4 * i, 4); if (f > 0.f && hp / mx <= f) b = e[0xC] + 1 + i; }
    }
    if (b == h->block) return;
    uint32_t d = X86_MEM32(model), list = gptr(d) ? X86_MEM32(d + 0x88u) : 0, blocks = e[0xE], c = 0;
    if (!gptr(list) || !blocks) return;
    while (c < 192 && gptr(X86_MEM32(list + 4u * c))) c++;
    if (!c || c % blocks || (uint32_t)b >= blocks) {
        if (g_health_logged++ < 4) { logs("damage stages: the model's parts don't match ("); logn(c); logs(" parts, "); logn(blocks); logs(" blocks)\r\n"); flush_log(); }
        h->block = b; return;
    }
    uint32_t n = c / blocks;
    for (uint32_t j = 0; j < n; j++) X86_MEM32(X86_MEM32(list + 4u * j) + 0x18u) = X86_MEM32(X86_MEM32(list + 4u * (j + (uint32_t)b * n)) + 0x18u);
    if (g_health_logged++ < 12) { logs("damage stages: actor "); logn(actor); logs(" shows block "); logn((uint32_t)b); logs("\r\n"); flush_log(); }
    h->block = b;
}


// ---- size objects (v53; Pym Lab's Pym Particle lockers) ----
// A stage object whose model name contains "pymgrow" or "pymshrink" (noted in sub_000A5DC0 as its collision is built) changes the
// size of a character that is KNOCKED INTO it: one that lost health in the last 1.2 s and is within 1.9 m of the object (level
// with it, 3 m up or down). Grow = 1.6 x, shrink = 0.5 x, for 20 s, then back; a new knock restarts it or swaps it. The size is the
// Z button's (ZSize: drawn size, radius, height). Switch off: mods\turlin_no_size_objects.txt.
static const float PYM_GROW = 1.6f, PYM_SHRINK = 0.5f, PYM_REACH = 1.9f; static const uint32_t PYM_MS = 20000u, PYM_HURT_MS = 1200u, PYM_AGAIN_MS = 2500u;
struct PymA { uint32_t actor; float hp; uint32_t hurt, until, again, seen, fix; float tgt[3]; uint32_t resp; };
static PymA g_pa[4]; static int g_pym_off = -1, g_pym_log = 0;
static bool pym_pos(uint8_t* base, uint32_t obj, float* o) {
    if (!gptr(obj)) return false;
    char nm[48]; sh_name(base, sh_model(base, obj), nm);
    if (!sh_has(nm, "pym")) return false;      // not ours any more (another match)
    uint32_t b = X86_MEM32(obj + 408u), m = gptr(b) ? X86_MEM32(b + 80u) : 0;
    if (!gptr(m)) return false;
    for (int k = 0; k < 3; k++) o[k] = X86_MEMF32(m + 96u + 4u * k);
    return sh_ok(o[0]) && sh_ok(o[1]) && sh_ok(o[2]);
}
// ---- the tunnel (v55; Pym Lab's quantum tunnel) ----
// Objects named "pymtunnel" (the device), "pymhome" (the middle of the fighting floor) and "pymdest" (the middle of another place's
// floor, any number). A character knocked into the tunnel (hurt in the last 1.2 s, within 4.6 m) sends EVERY character to a random
// destination, each keeping its place relative to the middle (at most 6 m out); after 30 s they all come back the same way.
// A move = the same shift on the character's matrix (actor+0x90) and on its rigid body's motion ([[actor+0x198]+0x50]: origin
// +0x60, swept centres of mass +0x70 / +0x80), its speed zeroed. A burst (pymTunnelFX) plays on each character, leaving and arriving.
static const float PYM_TUNNEL_REACH = 4.6f, PYM_KEEP = 6.f; static const uint32_t PYM_AWAY_MS = 30000u, PYM_TRAVEL_AGAIN_MS = 6000u;
struct PymTravel { int away; uint32_t until, again, camfix; float home[3], dest[3]; uint32_t destid, back; };
static PymTravel g_tv; static int g_tv_log = 0; static uint32_t g_tv_last = 0;      // v91: when the last tunnel trip happened
// v84: the warp comes PYM_WARP_DELAY_MS after the trigger (Alex: "delay the warp by a few seconds after the trigger"): the trigger
// shows TIME TRAVEL INITIATED at once and the warp itself (both ways) waits; the arrival card follows the warp.
static const uint32_t PYM_WARP_DELAY_MS = 3000u; static uint32_t g_tv_pend = 0; static int g_tv_pgo = 0;
static void pym_burst(X86Context& ctx, uint8_t* base, uint32_t actor, uint32_t name) {
    uint32_t fa[3] = { g_zmem + name, 0xFFu, 0xFFu };
    uint32_t fx = gcall(ctx, base, sub_00214300, 0, actor, fa, 3);
    if (gptr(fx)) gcall(ctx, base, 0, X86_MEM32(X86_MEM32(fx) + 0xE0u), fx, 0, 0);
}
// v56: an INSTANT move. v55 shifted the matrix and the rigid body's motion only, and the game then dragged the character (and the
// camera) across at its own speed: something else holds the position too. So every copy is shifted: each run of three floats that
// lies within 2.5 m of the character's position, in the actor (0x600 bytes), its controller, its rigid body, the body's motion and
// whatever the actor points at (0x100 bytes each; other characters left alone). For 1.5 s after a move, a character still more
// than 8 m from where it should be is shifted again from where it is now (pym_tick), and the camera's values are shifted too.
// v57: tolz = the tolerance up and down. v56's camera search used 60 m all round the lab's middle, which is within 60 m of ZERO on
// every axis: empty fields and the camera's direction vectors were "positions" too, one became the pointer 0xC3160000 (-150.0)
// and the game crashed. The lab floor is 18.8 m up, so 14 m up or down keeps zeros and unit vectors out; exact zeros never count.
static uint32_t pym_shift(uint8_t* base, uint32_t at, uint32_t len, const float* c, float tol, const float* d, float tolz = -1.f) {
    if (tolz < 0.f) tolz = tol;
    if (!gptr(at) || !gptr(at + len)) return 0;
    uint32_t n = 0;
    for (uint32_t o = 0; o + 12u <= len; o += 4u) {
        float x = X86_MEMF32(at + o), y = X86_MEMF32(at + o + 4u), z = X86_MEMF32(at + o + 8u);
        if (!(x == x && y == y && z == z) || x == 0.f || y == 0.f || z == 0.f) continue;
        float ax = x - c[0], ay = y - c[1], az = z - c[2];
        if (ax < 0) ax = -ax; if (ay < 0) ay = -ay; if (az < 0) az = -az;
        if (ax < tol && ay < tol && az < tolz) {
            X86_MEMF32(at + o) = x + d[0]; X86_MEMF32(at + o + 4u) = y + d[1]; X86_MEMF32(at + o + 8u) = z + d[2];
            n++; o += 8u;
        }
    }
    return n;
}
static uint32_t pym_shift_actor(uint8_t* base, uint32_t actor, const float* p, const float* d) {
    uint32_t ctl = X86_MEM32(actor + 0x3ECu), rb = X86_MEM32(actor + 0x198u), m = gptr(rb) ? X86_MEM32(rb + 0x50u) : 0;
    uint32_t n = pym_shift(base, actor, 0x600u, p, 2.5f, d);
    n += pym_shift(base, ctl, 0x200u, p, 2.5f, d) + pym_shift(base, rb, 0x100u, p, 2.5f, d) + pym_shift(base, m, 0x140u, p, 2.5f, d);
    for (uint32_t o = 0; o < 0x600u; o += 4u) {
        uint32_t q = X86_MEM32(actor + o);
        if (!gptr(q) || q == ctl || q == rb || q == m || (q >= actor && q < actor + 0x600u)) continue;
        bool other = false; for (int i = 0; i < 4; i++) other = other || q == g_pa[i].actor;
        if (!other) n += pym_shift(base, q, 0x100u, p, 2.5f, d);
    }
    if (gptr(m)) for (uint32_t k = 0; k < 3u; k++) X86_MEMF32(m + 0xD0u + 4u * k) = 0.f;
    // v73: v72's log: back from 2099 (150 m down) one fighter's health went 77 -> -157 at once on the lab floor, then the same at every
    // respawn = the game thinks it FELL 150 m: a height kept on its own (not as x,y,z, so the search above missed it) still holds the
    // old place's height. So every single float within 3 m of the old height in the actor, its controller, rigid body and motion is
    // moved by the height step too (after the triples above, those already moved are no longer near the old height). Logged.
    if (d[2] < -30.f) {      // only on a trip DOWN (a fall can only be counted that way)
        static int s_sl = 0; uint32_t ns = 0;
        uint32_t blk[4] = { actor, ctl, rb, m }, len[4] = { 0x600u, 0x200u, 0x100u, 0x140u };
        for (int b = 0; b < 4; b++) {
            if (!gptr(blk[b])) continue;
            for (uint32_t o = 0; o < len[b]; o += 4u) {
                float v = X86_MEMF32(blk[b] + o), e = v - p[2];
                if (!(e < 3.f && e > -3.f) || v == 0.f || (b == 0 && o >= 0x320u && o < 0x360u)) continue;      // never the health, energy or meters (v179)
                X86_MEMF32(blk[b] + o) = v + d[2]; ns++;
                if (s_sl < 60) { s_sl++; logs("tunnel: single height at "); logs(b == 0 ? "actor" : b == 1 ? "controller" : b == 2 ? "body" : "motion"); logs("+"); logx(o); logs(" moved too\r\n"); }
            }
        }
        // v87: Alex: "Warping to the old west killed me". Since v84 the warp comes 3 s after the knock, so a fighter is often in the
        // air (knocked away) when it happens, and the height its fall is counted from is then more than 3 m off its height: missed
        // above -> a 300 m fall on landing. The fields where that height was found on earlier trips are moved whenever they hold a
        // height of this place (within 40 m of the old height), however far off.
        static const uint16_t KNOWN[4][8] = { { 0xC4, 0x1F4, 0x204, 0x208, 0x288, 0x450, 0x47C, 0 }, { 0xE8, 0x174, 0x178, 0 }, { 0xC8, 0xE8, 0 }, { 0x44, 0x54, 0x64, 0 } };
        for (int b = 0; b < 4; b++) {
            if (!gptr(blk[b])) continue;
            for (int k = 0; k < 8 && KNOWN[b][k]; k++) {
                uint32_t o = KNOWN[b][k]; float v = X86_MEMF32(blk[b] + o), e = v - p[2];
                if (!(e < 40.f && e > -40.f) || v == 0.f) continue;
                X86_MEMF32(blk[b] + o) = v + d[2]; n++;
                static int s_kn = 0; if (s_kn < 40) { s_kn++; logs("tunnel: known height field "); logs(b == 0 ? "actor" : b == 1 ? "controller" : b == 2 ? "body" : "motion"); logs("+"); logx(o); logs(" moved ("); logn((uint32_t)(int)(e * 10.f + 1000.f)); logs(" dm off +1000)\r\n"); }
            }
        }
        n += ns;
    }
    return n;
}
static void pym_camera(uint8_t* base, const float* from, const float* to, int first);
static void pym_view_watch(uint8_t* base, uint32_t now);
static uint32_t g_vwuntil = 0; static int g_fall_log = 0; static int g_cam_log = 0, g_gl_log = 0;
static void pym_warp(X86Context& ctx, uint8_t* base, PymA* a, uint32_t now, const float* from, const float* to) {
    uint32_t actor = a->actor, mtx = actor + 0x90u;
    float p[3] = { X86_MEMF32(mtx + 48u), X86_MEMF32(mtx + 52u), X86_MEMF32(mtx + 56u) };
    if (!(sh_ok(p[0]) && sh_ok(p[1]) && sh_ok(p[2]))) return;
    float rx = p[0] - from[0], ry = p[1] - from[1], rz = p[2] - from[2], l = __builtin_sqrtf(rx * rx + ry * ry);
    if (l > PYM_KEEP) { rx *= PYM_KEEP / l; ry *= PYM_KEEP / l; }
    if (rz < 0.f) rz = 0.f; if (rz > 3.f) rz = 3.f;
    float d[3] = { to[0] + rx - p[0], to[1] + ry - p[1], to[2] + rz + 0.9f - p[2] };      // v65: 0.9 m over the marker (0.3 m could be INSIDE a raised bit of floor: through it, out of the world, dead)
    pym_burst(ctx, base, actor, 0xE0u);
    uint32_t n = pym_shift_actor(base, actor, p, d);
    for (int k = 0; k < 3; k++) a->tgt[k] = p[k] + d[k];
    a->fix = now + 1500u;
    pym_burst(ctx, base, actor, 0xE0u);
    if (g_tv_log < 40) { g_tv_log++; logs("tunnel: actor "); logn(actor); logs(" moved, "); logn(n); logs(" position values shifted\r\n"); flush_log(); }
}
// v69: THE TUNNEL'S WORDS. Alex: "Time Travel Initiated" when the trip starts, then "Year: ..." with "Location: ..." under it on
// arriving. The trip is instant, so one controller plays on the first character moved: pymTxtGo at once for 2.2 s (4.6 m up),
// then the place's own two lines for 4 s (spawn_delay 2.2, 2.8 m up; were the delay not honoured, the two do not overlap).
// Going: pymTextD<N>, N = the digit in the destination object's model name (pymdest1 = Quantum Realm, pymdest2 = 2099);
// coming back: pymTextHome. The pictures are textures of the STAGE (mua_pymtxtgo / mua_pymtxtd<N> / mua_pymtxthome): a stage
// without them, or a destination without a digit, shows nothing. They are particles in the world over that character, facing
// the camera, not a true screen overlay. Off switch: mods\turlin_no_tunnel_words.txt.
static uint32_t g_wmem = 0; static int g_words_off = -1;
static void pym_words(X86Context& ctx, uint8_t* base, uint32_t actor, int go) {
    if (g_words_off < 0) { char p[700]; path(p, "mods\\turlin_tunnel_words.txt"); g_words_off = GetFileAttributesA(p) == 0xFFFFFFFFu; }      // v70: OFF unless that file is there (Alex: "translucent and attached to" a fighter; a screen overlay is to come)
    if (g_words_off || (go && !g_tv.destid)) return;
    if (!g_wmem) { g_wmem = guest_malloc(ctx, base, 48u); if (!g_wmem) return; }
    const char* c = go ? "pymTextD0" : "pymTextHome"; uint32_t i = 0;
    for (; c[i]; i++) X86_MEM8(g_wmem + i) = (uint8_t)c[i];
    X86_MEM8(g_wmem + i) = 0;
    if (go) X86_MEM8(g_wmem + 8u) = (uint8_t)('0' + g_tv.destid);
    uint32_t fa[3] = { g_wmem, 0xFFu, 0xFFu };
    uint32_t fx = gcall(ctx, base, sub_00214300, 0, actor, fa, 3);
    if (gptr(fx)) gcall(ctx, base, 0, X86_MEM32(X86_MEM32(fx) + 0xE0u), fx, 0, 0);
    if (g_tv_log < 40) { g_tv_log++; logs("tunnel: words "); logs(go ? "for place " : "for home "); logn(go ? g_tv.destid : 0u); logs(gptr(fx) ? " started\r\n" : " NOT started (no such effect)\r\n"); flush_log(); }
}
// v74: Alex: "the real issue here is still the slow camera. Why can't you just do it as a camera cut?" No camera-cut call of the
// game's is known yet, and moving the camera's positions (v56-v73) never stopped its glide. So it is HIDDEN: after a trip the
// whole-screen white flash (pymTunnelFlash, 0.9 s) is started again every 0.35 s until the camera stands within 12 m (height) of
// the place everyone is at, for 7 s at most; the screen then clears on the new place = a cut.
static uint32_t pym_viewnow();
static uint32_t g_hmem = 0, g_hold_until = 0, g_hold_last = 0, g_snapped = 0; static int g_hold_log = 0;
static void pym_hold(X86Context& ctx, uint8_t* base, uint32_t actor, uint32_t now) {
    if (!g_hold_until) return;
    if (now >= g_hold_until || now + 8000u < g_hold_until) { g_hold_until = 0; if (g_hold_log < 30) { g_hold_log++; logs("tunnel: screen hold ended (4 s)\r\n"); flush_log(); } return; }
    // v77: v76's log: the portal view's position is moved at once (so v74's "arrived" test ended the hold at once) but the picture still
    // slides. Now: the hold ends 0.25 s after a real camera snap, else after 4 s.
    if (g_snapped && now - g_snapped >= 250u) { g_hold_until = 0; g_snapped = 0; if (g_hold_log < 30) { g_hold_log++; logs("tunnel: the camera was snapped: the screen clears\r\n"); flush_log(); } return; }
    if (now - g_hold_last < 350u) return;
    g_hold_last = now;
    if (!g_hmem) { g_hmem = guest_malloc(ctx, base, 32u); if (!g_hmem) return; const char* c = "pymTunnelHold"; uint32_t i = 0; for (; c[i]; i++) X86_MEM8(g_hmem + i) = (uint8_t)c[i]; X86_MEM8(g_hmem + i) = 0; }
    uint32_t fa[3] = { g_hmem, 0xFFu, 0xFFu };
    uint32_t fx = gcall(ctx, base, sub_00214300, 0, actor, fa, 3);
    if (gptr(fx)) gcall(ctx, base, 0, X86_MEM32(X86_MEM32(fx) + 0xE0u), fx, 0, 0);
}
// v76: THE CAMERA CUT. The fight camera is a 1360-byte tSimCamera (constructor 0x37890, memory tag "GameInfo:tSimCamera"; the
// "views" the portal walk is handed ARE these: +0x30 position, +0x10 forward, +0x1F4 the actor it follows). Its method 0x37C00
// calls 0x379F0(0, 0, 0, 0), which puts the camera straight behind its actor with no glide (what a new match does). So after a trip
// every known camera whose +0x1F4 is one of the fighters is snapped, on the move and on the next frames (positions settle).
static uint32_t g_views[4], g_camview = 0;
static uint32_t g_snap_until = 0, g_snap_last = 0; static int g_snap_log = 0;
// v77: v76 snapped nothing: the portal walk's "view" is NOT the tSimCamera (no fighter at its +0x1F4). So the cameras are found by
// search: committed guest memory is scanned for each fighter's address at some p; c = p - 0x1F4 is a tSimCamera if its +1324 and
// +1340 hold 1.0 (the constructor's constants) and +928 is a guest pointer. Found once (on the first trip of a match), checked
// again on every trip. Logged with the view pointer (+928) and position.
struct MemInfo;
static uint32_t g_tsc[8], g_tsn = 0, g_tsc_match = 0; static int g_tsc_log = 0;
// v78: v77 found one object (0x7A92BC, position 0,0,0, its +928 pointing inside itself) = not a camera; the picture still slid. The
// portal walk's view is the camera's RENDER view: tSimCamera +928 = 0x2092E0(...) = the view (the old note "[[0x4B4080] + 0x3A0]"
// = +928 too). So a camera c is the one with [c + 928] == a portal view, and the constructor's 1.0 at +1324 or +1340.
static bool pym_is_tsc(uint8_t* base, uint32_t c) {
    if (!gptr(c) || !gptr(c + 1360u)) return false;
    uint32_t v = X86_MEM32(c + 928u); bool view = false;
    for (int i = 0; i < 4; i++) view = view || (v && v == g_views[i]);
    return view && !(c & 15u);      // v79: v78 found nothing with 1.0 at +1324 / +1340 (changed in play); tSimCameras are allocated 16-aligned (0x276E30(1360, tag, line, 2, 16, 0))
}
static void pym_camsearch(uint8_t* base);

static uint32_t g_cw_until = 0, g_cw_last = 0; static int g_cw_log = 0;
static void pym_flog(uint8_t* base, const char* n, uint32_t a) { logs(n); logn((uint32_t)(int)(X86_MEMF32(a) * 10.f + 100000.f)); logs(","); logn((uint32_t)(int)(X86_MEMF32(a + 4u) * 10.f + 100000.f)); logs(","); logn((uint32_t)(int)(X86_MEMF32(a + 8u) * 10.f + 100000.f)); }
// v80: the camera watch: for 2.5 s after a trip, every frame (0.1 s apart), the camera's fields that could glide (dm, +100000):
// focus +176, look-at +192, prev copies +560 / +576, +640 / +656, position +912, +864, and the followed actor's position.
static void pym_camwatch(uint8_t* base, uint32_t now) {
    if (!g_cw_until || now >= g_cw_until || now + 3000u < g_cw_until) { g_cw_until = 0; return; }
    if (now - g_cw_last < 100u || g_cw_log >= 160) return;
    g_cw_last = now;
    for (uint32_t i = 0; i < g_tsn && i < 2u; i++) {
        uint32_t c = g_tsc[i]; if (!gptr(c)) continue;
        uint32_t t = X86_MEM32(c + 0x1F4u);
        g_cw_log++;
        logs("camwatch "); logx(c); logs(" t "); logn(now % 100000u);
        pym_flog(base, " focus ", c + 176u); pym_flog(base, " look ", c + 192u); pym_flog(base, " pos ", c + 912u); pym_flog(base, " p560 ", c + 560u);
        pym_flog(base, " p576 ", c + 576u); pym_flog(base, " p640 ", c + 640u); pym_flog(base, " p656 ", c + 656u); pym_flog(base, " p864 ", c + 864u);
        if (gptr(t)) pym_flog(base, " actor ", t + 0xC0u);
        logs(" m276 "); logn(X86_MEM32(c + 276u)); logs("\r\n"); flush_log();
    }
}
static void pym_snap(X86Context& ctx, uint8_t* base, uint32_t now) {
    pym_camwatch(base, now);
    if (!g_snap_until) return;
    if (now >= g_snap_until || now + 2000u < g_snap_until) { g_snap_until = 0; return; }
    if (now == g_snap_last) return;
    g_snap_last = now;
    if (now - (g_snap_until - 600u) < 40u) pym_camsearch(base);      // v79: search on the trip's first frames only
    for (uint32_t i = 0; i < g_tsn; i++) {
        uint32_t v = g_tsc[i]; if (!pym_is_tsc(base, v)) continue;
        uint32_t t = X86_MEM32(v + 0x1F4u); bool fighter = false;
        for (int k = 0; k < 4; k++) fighter = fighter || (t && t == g_pa[k].actor);
        if (!fighter) { t = 0; uint32_t best = 0; for (int k = 0; k < 4; k++) if (gptr(g_pa[k].actor) && (!best || g_pa[k].actor < best)) best = g_pa[k].actor; t = best; }      // no fighter of its own: the first fighter
        if (!gptr(t)) continue;
        uint32_t aa[4] = { 0u, t, 0u, 0u };
        gcall(ctx, base, sub_000379F0, 0, v, aa, 4); if (!g_snapped) g_snapped = now ? now : 1u;
        if (g_snap_log < 40) { g_snap_log++; logs("tunnel: camera "); logx(v); logs(" snapped behind actor "); logn(t); logs(", now at "); logn((uint32_t)(int)(X86_MEMF32(v + 0x30u) + 1000.f)); logs(","); logn((uint32_t)(int)(X86_MEMF32(v + 0x34u) + 1000.f)); logs(","); logn((uint32_t)(int)(X86_MEMF32(v + 0x38u) + 1000.f)); logs(" (+1000)\r\n"); flush_log(); }
    }
}
// v82: THE CAMERA CUT AT THE DRAWING. v81 cut nothing (no "cut:" line): it waited for the camera's focus (+176) to jump before the
// update, but the update itself sets the focus, so every trip looked like "no jump". Worse, the camera update (0x38140) and the
// game's own snap (0x379F0) both do NOTHING while the followed actor's +36 (its portal sector, also copied to the camera's +932) is
// 0, which may be why snapping never held. So now the cut is made where the picture is taken: tSimCamera's draw (0x3A590, called
// right after the update; it builds the view from the matrix +864..+911, +912 = position). Per camera, on settled frames the
// offset from the followed actor (+500 -> +0xC0) and the turn are noted; when the actor's position jumps (a trip, > 20 m) the
// camera's old copies (x,y,z triples within 15 m of the old position / old actor / old focus, longer than 3) are moved by the jump,
// and until the camera's own position agrees (0.75 m) or 8 s pass, position and turn are set to the noted ones around the actor
// just before each draw. Diagnostics for the first 16 draws of each cut: the camera's own z, the actor's z, the focus z, the
// actor's +36, the camera's +932, how many updates ran and whether they moved +912.
struct PymCut { uint32_t c, seen, cut, logs, upd, updmoved; float off[3], rot[12], pos[3], act[3], foc[3]; int have; };
static PymCut g_cut[4]; static int g_cut_log = 0;
static PymCut* pym_cutcam(uint8_t* base, uint32_t c, uint32_t now) {
    if (!gptr(c) || !gptr(c + 1360u)) return 0;
    PymCut* k = 0; int old = 0;
    for (int i = 0; i < 4; i++) { if (g_cut[i].c == c) k = &g_cut[i]; if (g_cut[i].seen < g_cut[old].seen) old = i; }
    if (!k) { k = &g_cut[old]; *k = PymCut{}; k->c = c; }
    k->seen = now ? now : 1u;
    return k;
}
static float pym_d2(const float* a, const float* b) { float x = a[0] - b[0], y = a[1] - b[1], z = a[2] - b[2]; return x * x + y * y + z * z; }
X86_FUNC(sub_00038140) { g_gb = base;      // the update: only counted (and whether it moved the position) during a cut
    uint32_t c = ctx.ecx, now = X86_MEM32(CLOCK);
    PymCut* k = 0; for (int i = 0; i < 4; i++) if (g_cut[i].c == c && c) k = &g_cut[i];
    float z0 = k && gptr(c) ? X86_MEMF32(c + 920u) : 0.f;
    __imp__sub_00038140(ctx, base);
    if (k && k->cut) { k->upd++; if (X86_MEMF32(c + 920u) != z0) k->updmoved++; }
    (void)now;
}
// v88: Alex: "The camera will sometimes shift to way above the time travel arena, then slowly pan back down to us" = v87's log: after
// 4 of 6 trips the camera's own position (+912) was still at the OLD place 8 s later, the forced cut gave up and the picture jumped
// to it and glided. Its update is not tSimCamera::Update (never called for this camera), and every copy of the old position INSIDE
// the camera was already moved, so the gliding state lives elsewhere. At a trip now ALL guest memory is searched once for copies of
// the camera's old position (x, y, z each within 0.6 m) outside the camera, and they are moved with the trip too (logged); and the
// forced cut no longer gives up at 8 s (30 s).
static uint32_t pym_cut_memscan(uint8_t* base, uint32_t c, const float* old, const float* d) {
    uint32_t n = 0; uint64_t a = 0x10000ull; static int s_ml = 0;
    while (a < 0x04000000ull) {
        MemInfo mi;
        if (!VirtualQuery(g_gb + a, &mi, sizeof mi) || !mi.size) break;
        uint64_t lo = (uint64_t)((uint8_t*)mi.base - g_gb), hi = lo + mi.size;
        if (hi > 0x04000000ull) hi = 0x04000000ull;
        if (mi.state == 0x1000u && !(mi.prot & 0x101u) && mi.prot && (mi.prot & 0x44u)) {      // committed, readable + writable
            for (uint32_t p = (uint32_t)((a + 3ull) & ~3ull), e = (uint32_t)hi; p + 12u <= e; p += 4u) {
                float x = X86_MEMF32(p); float ex = x - old[0];
                if (!(ex < 0.6f && ex > -0.6f)) continue;
                float y = X86_MEMF32(p + 4u), z = X86_MEMF32(p + 8u), ey = y - old[1], ez = z - old[2];
                if (!(ey < 0.6f && ey > -0.6f && ez < 0.6f && ez > -0.6f)) continue;
                if (p >= c && p < c + 1360u) continue;
                X86_MEMF32(p) = x + d[0]; X86_MEMF32(p + 4u) = y + d[1]; X86_MEMF32(p + 8u) = z + d[2]; n++;
                if (s_ml < 60) { s_ml++; logs("cut: a copy of the camera's old position at "); logx(p); logs(" (camera "); logx(c); logs(p > c ? " + " : " - "); logx(p > c ? p - c : c - p); logs(") moved with the trip\r\n"); }
                p += 8u;
                if (n >= 64u) return n;
            }
        }
        if (hi <= a) break;
        a = hi;
    }
    return n;
}
// v89: Alex: "these camera rules are affecting the rest of the game now. Can we isolate these camera settings to this stage only?"
// The draw-time cut saw every big jump of a fighter (a respawn, a throw that carries, an intro) on ANY stage as a trip. Now it only
// works while the world being drawn is the PymTech Lab (it has place-tagged batches) and its own home marker (pymhome) is loaded and still ours (pym_pos checks the model name), checked once a frame.
static bool pym_here(uint8_t* base, uint32_t now);
X86_FUNC(sub_0003A590) { g_gb = base;
    uint32_t c = ctx.ecx, now = X86_MEM32(CLOCK);
    if (!pym_here(base, now)) {      // v89: not the PymTech Lab: the game's own camera, untouched
        for (int i = 0; i < 4; i++) if (g_cut[i].c == c) { g_cut[i].cut = 0; g_cut[i].have = 0; }
        __imp__sub_0003A590(ctx, base); return;
    }
    PymCut* k = pym_cutcam(base, c, now);
    uint32_t t = k ? X86_MEM32(c + 500u) : 0u;
    if (!k || !gptr(t) || !gptr(t + 0xD0u)) { __imp__sub_0003A590(ctx, base); return; }
    float act[3], pos[3], foc[3];
    for (int j = 0; j < 3; j++) { act[j] = X86_MEMF32(t + 0xC0u + 4u * j); pos[j] = X86_MEMF32(c + 912u + 4u * j); foc[j] = X86_MEMF32(c + 176u + 4u * j); }
    if (act[0] != act[0] || act[2] != act[2]) { __imp__sub_0003A590(ctx, base); return; }
    if (!k->cut && k->have && pym_d2(act, k->act) > 400.f) {      // the actor jumped: a trip. Move the camera's old copies with it.
        float d[3]; for (int j = 0; j < 3; j++) d[j] = act[j] - k->act[j];
        int n = 0;
        for (uint32_t o = 0; o + 12u <= 1360u; o += 4u) {
            float q[3] = { X86_MEMF32(c + o), X86_MEMF32(c + o + 4u), X86_MEMF32(c + o + 8u) };
            if (q[0] != q[0] || q[1] != q[1] || q[2] != q[2] || q[0] * q[0] + q[1] * q[1] + q[2] * q[2] < 9.f) continue;
            if (pym_d2(q, k->pos) >= 225.f && pym_d2(q, k->act) >= 225.f && pym_d2(q, k->foc) >= 225.f) continue;
            for (int j = 0; j < 3; j++) X86_MEMF32(c + o + 4u * j) = q[j] + d[j];
            if (g_cut_log < 200) { g_cut_log++; logs("cut: camera "); logx(c); logs(" +"); logn(o); logs(" moved with the trip (was z "); logn((uint32_t)(int)(q[2] * 10.f + 100000.f)); logs(")\r\n"); }
            n++; o += 8u;
        }
        static uint32_t s_lastscan = 0; uint32_t nm = 0;
        if (g_tv_last && now - g_tv_last < 1500u && (!s_lastscan || now - s_lastscan > 1500u)) { s_lastscan = now ? now : 1u; nm = pym_cut_memscan(base, c, pos, d); }      // v88; v91: only just after a tunnel trip, at most every 1.5 s (a respawn is not a trip)
        if (g_cut_log < 200) { g_cut_log++; logs("cut: "); logn(nm); logs(" copies of the camera's old position found outside it\r\n"); }
        k->cut = now ? now : 1u; k->logs = 0; k->upd = 0; k->updmoved = 0;
        if (g_cut_log < 200) { g_cut_log++; logs("cut: camera "); logx(c); logs(" follows actor "); logn(t); logs(", trip step z "); logn((uint32_t)(int)(d[2] * 10.f + 100000.f)); logs(" dm (+100000), "); logn((uint32_t)n); logs(" old copies moved\r\n"); }
        flush_log();
        for (int j = 0; j < 3; j++) pos[j] = X86_MEMF32(c + 912u + 4u * j);
    }
    if (k->cut) {
        float want[3]; for (int j = 0; j < 3; j++) want[j] = act[j] + k->off[j];
        float e = pym_d2(pos, want);
        if (k->logs < 16 && g_cut_log < 200) {
            k->logs++; g_cut_log++;
            logs("cut: draw "); logn(k->logs); logs(" t "); logn(now - k->cut); logs(" camera z "); logn((uint32_t)(int)(pos[2] * 10.f + 100000.f));
            logs(" wanted z "); logn((uint32_t)(int)(want[2] * 10.f + 100000.f)); logs(" focus z "); logn((uint32_t)(int)(foc[2] * 10.f + 100000.f));
            logs(" actor z "); logn((uint32_t)(int)(act[2] * 10.f + 100000.f)); logs(" actor+36 "); logx(X86_MEM32(t + 36u)); logs(" cam+932 "); logx(X86_MEM32(c + 932u));
            logs(" updates "); logn(k->upd); logs(" that moved it "); logn(k->updmoved); logs(" off by "); logn((uint32_t)(int)(__builtin_sqrtf(e) * 100.f)); logs(" cm\r\n"); flush_log();
        }
        if ((e < 0.5625f && now - k->cut > 100u) || now - k->cut > 30000u) {      // v88: 30 s (was 8)
            if (g_cut_log < 200) { g_cut_log++; logs("cut: camera "); logx(c); logs(e < 0.5625f ? " agrees again after " : " given up after "); logn(now - k->cut); logs(" ms\r\n"); flush_log(); }
            k->cut = 0;
        } else {
            for (int j = 0; j < 3; j++) X86_MEMF32(c + 912u + 4u * j) = want[j];
            for (int j = 0; j < 12; j++) X86_MEMF32(c + 864u + 4u * j) = k->rot[j];
            __imp__sub_0003A590(ctx, base);
            for (int j = 0; j < 3; j++) k->act[j] = act[j];
            return;
        }
    }
    float off[3]; for (int j = 0; j < 3; j++) off[j] = pos[j] - act[j];
    if (off[0] * off[0] + off[1] * off[1] + off[2] * off[2] <= 900.f) {      // a settled camera: note it
        for (int j = 0; j < 3; j++) { k->off[j] = off[j]; k->pos[j] = pos[j]; k->foc[j] = foc[j]; }
        for (int j = 0; j < 12; j++) k->rot[j] = X86_MEMF32(c + 864u + 4u * j);
        k->have = 1;
    }
    for (int j = 0; j < 3; j++) k->act[j] = act[j];
    __imp__sub_0003A590(ctx, base);
}
// v83: THE TUNNEL CARDS AS HUD OVERLAYS (the CLASH / RING OUT system). mods\HUD\hudENG.2.xsh carries one picture,
// ovr_pymcardsENG (512 x 368: 2 x 4 cards of 256 x 92, 8-bit in the shared overlay palette, the card colours in its free slots
// 212..247), and overlay1 (the page it is packed into) grown to 512 x 512. The 13 overlay messages are fixed records at 0x472B88
// (0x78 bytes: +0 modes, +8 name, +88 screen x, +92 y, +96 / +100 / +104 / +108 = u0 v0 u1 v1 on the page, +112 / +116 size);
// HUD::LoadOverlays (0x11E90, once for "overlay1", once for "overlay2") packs the pictures of the records of the page whose mode
// bits match. Record 11 ("complete") is mission-only; in other modes (HUD +16777 set) it is lent to the cards while overlay1
// is packed (all mode bits, name "pymcards"), then given back its own modes and name. To show card k, record 11's place on the page
// is narrowed to that card and drawn 1.5 x, centred, and an overlay slot is started the way the game starts VANQUISHED (tracks
// 0x4A2BF8: in over 14 frames, held, out by 100; flare = VANQUISHED's): slot +0 = record 11, +4 = 0, 0x18720(slot + 8, ...),
// slot +20 = 1. Slots = HUD + 14788 and + 14812 (the free one). Card order: 0 TIME TRAVEL INITIATED, 1 PRESENT DAY, 2 + place.
static uint32_t g_hudov = 0, g_card_hud = 0; static int g_card_log = 0;
static float g_card_uv[4], g_card_x0 = 0.f; static bool g_card_ok = false;
X86_FUNC(sub_00018F20) { g_gb = base; g_hudov = ctx.ecx; __imp__sub_00018F20(ctx, base); }
X86_FUNC(sub_00011E90) { g_gb = base;
    uint32_t hud = ctx.ecx, nm = X86_MEM32(ctx.esp + 4u), R = 0x472B88u + 11u * 0x78u;
    bool one = gptr(nm) && X86_MEM8(nm) == 'o' && X86_MEM8(nm + 7u) == '1' && X86_MEM8(nm + 8u) == 0;      // "overlay1"
    bool lend = one && gptr(hud) && X86_MEM8(hud + 16777u) != 0;
    uint8_t keep[48]; uint8_t mode = 0;
    if (lend) {
        mode = X86_MEM8(R); for (uint32_t i = 0; i < 48u; i++) keep[i] = X86_MEM8(R + 8u + i);
        X86_MEM8(R) = 0xFF; const char* n = "pymcards"; uint32_t i = 0; for (; n[i]; i++) X86_MEM8(R + 8u + i) = (uint8_t)n[i]; X86_MEM8(R + 8u + i) = 0;
        X86_MEMF32(R + 112u) = 0.f;
    }
    __imp__sub_00011E90(ctx, base);
    if (!lend) return;
    X86_MEM8(R) = mode; for (uint32_t i = 0; i < 48u; i++) X86_MEM8(R + 8u + i) = keep[i];
    g_card_ok = X86_MEMF32(R + 112u) > 500.f;       // packed (512 wide)
    if (g_card_ok) { for (int j = 0; j < 4; j++) g_card_uv[j] = X86_MEMF32(R + 96u + 4u * j); g_card_x0 = X86_MEMF32(R + 88u); g_card_hud = hud; }
    if (g_card_log < 20) { g_card_log++; logs(g_card_ok ? "cards: the tunnel cards are on the overlay page (uv " : "cards: the tunnel cards were NOT packed (no ovr_pymcardsENG in hudENG.2.xsh: is mods\\Stages\\PymLab_overlayENG.xsh there, did the stage overlays line above say it was joined, and is the game in English?) (uv ");
        for (int j = 0; j < 4; j++) { logn((uint32_t)(int)(X86_MEMF32(R + 96u + 4u * j) * 10000.f)); logs(j < 3 ? "," : ""); }
        logs(" /10000, size "); logn((uint32_t)(int)X86_MEMF32(R + 112u)); logs("x"); logn((uint32_t)(int)X86_MEMF32(R + 116u)); logs(")\r\n"); flush_log(); }
}
// generated by scratchpad/hudcards/mkcards2.py: the tunnel card strips in ovr_pymcardsENG (512 x 362)
static const float PYMC_PW = 512.f, PYMC_PH = 362.f;
struct PymStrip { int card, line, x, y, w, h, n; short b[44]; };
static const PymStrip PYMC_S[] = {
    { 0, 0, 0, 0, 481, 38, 21, { 18, 42, 64, 88, 110, 134, 156, 180, 202, 226, 248, 272, 294, 318, 340, 364, 386, 410, 432, 456, 481, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 } },      // TIME TRAVEL INITIATED
    { 1, 0, 0, 40, 398, 38, 17, { 19, 43, 66, 90, 114, 138, 162, 185, 209, 233, 256, 280, 304, 328, 352, 375, 398, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 } },      // YEAR: PRESENT DAY
    { 1, 1, 0, 302, 344, 32, 17, { 22, 42, 62, 82, 102, 122, 142, 162, 182, 202, 222, 242, 262, 282, 302, 322, 344, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 } },      // LOCATION: PYM LAB
    { 2, 0, 0, 80, 311, 38, 13, { 19, 43, 68, 92, 116, 140, 164, 188, 212, 237, 261, 285, 311, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 } },      // YEAR: UNKNOWN
    { 2, 1, 0, 234, 446, 32, 23, { 21, 41, 60, 79, 98, 117, 137, 156, 175, 194, 213, 233, 252, 271, 290, 309, 329, 348, 367, 386, 405, 425, 446, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 } },      // LOCATION: QUANTUM REALM
    { 3, 0, 0, 120, 239, 38, 10, { 19, 44, 68, 92, 116, 140, 164, 188, 213, 239, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 } },      // YEAR: 2099
    { 3, 1, 0, 268, 390, 32, 20, { 22, 41, 60, 80, 99, 119, 138, 158, 177, 197, 216, 235, 255, 274, 294, 313, 333, 352, 372, 390, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 } },      // LOCATION: NUEVA YORK
    { 4, 0, 241, 120, 229, 38, 10, { 19, 42, 65, 88, 111, 134, 157, 180, 203, 229, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 } },      // YEAR: 1922
    { 4, 1, 0, 200, 451, 32, 26, { 21, 38, 55, 72, 90, 107, 124, 141, 158, 175, 193, 210, 227, 244, 261, 278, 296, 313, 330, 347, 364, 382, 399, 416, 433, 451, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 } },      // LOCATION: CITY OF NEW YORK
    { 5, 0, 0, 160, 220, 38, 10, { 19, 42, 65, 88, 111, 134, 157, 180, 203, 220, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 } },      // YEAR: 1871
    { 5, 1, 0, 336, 508, 26, 41, { 16, 28, 41, 53, 65, 77, 90, 102, 114, 126, 139, 151, 163, 175, 188, 200, 212, 224, 236, 249, 261, 273, 285, 298, 310, 322, 334, 347, 359, 371, 383, 395, 408, 420, 432, 444, 457, 469, 481, 493, 508, 0, 0, 0 } },      // LOCATION: WESTCHESTER SETTLEMENT NEW YORK
};
static const int PYMC_NS = 11;
// v85: TYPED CARDS (Alex: "a typing animation with the text, one letter at a time"). Each line of a card is its own strip in
// ovr_pymcardsENG (table above: place on the picture, size, letter count, and the right edge of each letter); a line plays in its
// own overlay slot (A = HUD + 14788, B = + 14812). It starts showing its first letter; every PYMC_MS one more letter is uncovered by
// rebuilding the slot's quads (each track's instance +16: 0x20270(page, x, y, w, h, 1, 1) and uv 0x1FEC0(u0, v0, u1, v1)) with the
// width cut at that letter's edge, the left edge staying put (the line ends up centred). The fade (VANQUISHED's tracks) is held at
// full once it has faded in: its channel players' time / key / value are noted 0.6 s after the start and put back every frame
// until the line is let go. TIME TRAVEL INITIATED (slot A) is let go 1.5 s after it is typed; an arrival card types the YEAR line
// (A), then the LOCATION line (B), and both are let go 2 s after the last letter. A warp stops whatever is still showing.
static const uint32_t PYMC_MS = 55u;
// v93: v92 crashed at a new round reading freed memory (0xDDDDDDDD) in the HUD code. Record 11's flare entry was left as a COPY of
// VANQUISHED's (same sprite pointers), so whatever the game frees per flare entry could be freed twice. Now entry 11 is copied only
// while one of our lines is up and put back (its own 28 bytes) as soon as none is - and at a warp or a new round.
static uint32_t g_fl11[7]; static bool g_fl11_lent = false;
static void pymc_flare_back(uint8_t* base) {
    uint32_t F = X86_MEM32(0x4A2BE8u);
    if (g_fl11_lent && gptr(F)) for (uint32_t q = 0; q < 7u; q++) X86_MEM32(F + 11u * 28u + 4u * q) = g_fl11[q];
    g_fl11_lent = false;
}
struct PymLine { int s; uint32_t start, due, release, snapped; int shown, after; float x, y, z; uint32_t snap[2][4][3]; };
static PymLine g_ln[2] = { { -1 }, { -1 } };
static int pymc_strip(int card, int line) { for (int i = 0; i < PYMC_NS; i++) if (PYMC_S[i].card == card && PYMC_S[i].line == line) return i; return -1; }
static float pymc_zoom(int card) { float w = 1.f; for (int i = 0; i < PYMC_NS; i++) if (PYMC_S[i].card == card && PYMC_S[i].w > w) w = (float)PYMC_S[i].w; float z = 600.f / w; return z > 1.4f ? 1.4f : z; }
static void pymc_stop(X86Context& ctx, uint8_t* base, int i) {
    if (!gptr(g_hudov)) return;
    uint32_t sl = g_hudov + 4u + 24u * (uint32_t)i;
    if (X86_MEM8(sl + 20u) && X86_MEM32(sl) == 11u) {      // only our own line, never a game message
        uint32_t n = X86_MEM32(sl + 16u); if (n > 2u) n = 2u;
        for (uint32_t t = 0; t < n; t++) { uint32_t trk = X86_MEM32(sl + 8u + 4u * t); if (gptr(trk)) gcall(ctx, base, sub_0001A0F0, 0, trk, 0, 0); }
        X86_MEM32(sl + 16u) = 0; X86_MEM8(sl + 20u) = 0; X86_MEM32(sl) = 13u; X86_MEM32(sl + 4u) = 2u;
    }
}
static void pymc_rect(int s, int shown, float* uv, float* w) {      // the strip, cut after letter "shown"
    const PymStrip& S = PYMC_S[s]; float du = g_card_uv[2] - g_card_uv[0], dv = g_card_uv[3] - g_card_uv[1];
    int cut = shown >= S.n ? S.w : S.b[shown - 1];
    uv[0] = g_card_uv[0] + du * (float)S.x / PYMC_PW; uv[2] = g_card_uv[0] + du * (float)(S.x + cut) / PYMC_PW;
    uv[1] = g_card_uv[1] + dv * (float)S.y / PYMC_PH; uv[3] = g_card_uv[1] + dv * (float)(S.y + S.h) / PYMC_PH; *w = (float)cut;
}
static void pymc_start(X86Context& ctx, uint8_t* base, int i) {
    PymLine& L = g_ln[i]; uint32_t R = 0x472B88u + 11u * 0x78u, F = X86_MEM32(0x4A2BE8u);
    if (!g_card_ok || !gptr(g_hudov) || !gptr(F) || L.s < 0) { if (g_card_log < 40) { g_card_log++; logs("cards: a line was not shown (no page / no overlay player yet)\r\n"); flush_log(); } L.s = -1; return; }
    pymc_stop(ctx, base, i);
    float uv[4], w; L.shown = 1; pymc_rect(L.s, 1, uv, &w);
    for (int j = 0; j < 4; j++) X86_MEMF32(R + 96u + 4u * j) = uv[j];
    X86_MEMF32(R + 112u) = w * L.z; X86_MEMF32(R + 116u) = (float)PYMC_S[L.s].h * L.z;
    X86_MEMF32(R + 88u) = L.x; X86_MEMF32(R + 92u) = L.y;
    if (!g_fl11_lent) { for (uint32_t q = 0; q < 7u; q++) g_fl11[q] = X86_MEM32(F + 11u * 28u + 4u * q); g_fl11_lent = true; }      // v93: kept to put back
    for (uint32_t q = 0; q < 28u; q += 4u) X86_MEM32(F + 11u * 28u + q) = X86_MEM32(F + 28u + q);      // record 11's flare = VANQUISHED's (while ours is up)
    uint32_t sl = g_hudov + 4u + 24u * (uint32_t)i;
    X86_MEM32(sl) = 11u; X86_MEM32(sl + 4u) = 0u;
    uint32_t aa[4] = { 0x4A2BF8u, 2u, X86_MEM32(F + 28u + 24u), R };
    gcall(ctx, base, sub_00018720, 0, sl + 8u, aa, 4);
    X86_MEM8(sl + 20u) = 1;
    uint32_t now = X86_MEM32(CLOCK); L.start = now ? now : 1u; L.due = 0; L.snapped = 0; L.release = 0;
    if (g_card_log < 60) { g_card_log++; logs("cards: typing line "); logn((uint32_t)L.s); logs(" in slot "); logx(sl); logs("\r\n"); flush_log(); }
}
static void pymc_type(X86Context& ctx, uint8_t* base, int i, int shown) {      // uncover up to letter "shown"
    PymLine& L = g_ln[i]; uint32_t sl = g_hudov + 4u + 24u * (uint32_t)i, tex = X86_MEM32(X86_MEM32(0x4A2BE8u) + 28u + 24u);
    if (!X86_MEM8(sl + 20u) || X86_MEM32(sl) != 11u) return;
    float uv[4], w; pymc_rect(L.s, shown, uv, &w); L.shown = shown;
    uint32_t n = X86_MEM32(sl + 16u); if (n > 2u) n = 2u;
    for (uint32_t t = 0; t < n; t++) {
        uint32_t trk = X86_MEM32(sl + 8u + 4u * t), inst = gptr(trk) ? X86_MEM32(trk + 8u) : 0u;
        if (!gptr(inst)) continue;
        float fx = L.x, fy = L.y, fw = w * L.z, fh = (float)PYMC_S[L.s].h * L.z, one = 1.f;
        uint32_t a7[7] = { tex, *(uint32_t*)&fx, *(uint32_t*)&fy, *(uint32_t*)&fw, *(uint32_t*)&fh, *(uint32_t*)&one, *(uint32_t*)&one };
        gcall(ctx, base, sub_00020270, 0, inst + 16u, a7, 7);
        uint32_t a4[4] = { *(uint32_t*)&uv[0], *(uint32_t*)&uv[1], *(uint32_t*)&uv[2], *(uint32_t*)&uv[3] };
        gcall(ctx, base, sub_0001FEC0, 0, inst + 16u, a4, 4);
    }
}
static void pymc_hold(uint8_t* base, int i, bool take) {      // note / put back the fade's place
    PymLine& L = g_ln[i]; uint32_t sl = g_hudov + 4u + 24u * (uint32_t)i;
    if (!X86_MEM8(sl + 20u) || X86_MEM32(sl) != 11u) return;
    for (uint32_t t = 0; t < 2u && t < X86_MEM32(sl + 16u); t++) {
        uint32_t trk = X86_MEM32(sl + 8u + 4u * t); if (!gptr(trk)) continue;
        uint32_t def = X86_MEM32(trk), arr = X86_MEM32(trk + 4u); if (!gptr(def) || !gptr(arr)) continue;
        uint32_t nc = X86_MEM32(def + 4u); if (nc > 4u) nc = 4u;
        for (uint32_t c = 0; c < nc; c++) { uint32_t ch = X86_MEM32(arr + 4u * c); if (!gptr(ch)) continue;
            for (uint32_t f = 0; f < 3u; f++) { if (take) L.snap[t][c][f] = X86_MEM32(ch + 4u + 4u * f); else X86_MEM32(ch + 4u + 4u * f) = L.snap[t][c][f]; } }
    }
}
static void pymc_show_card(uint32_t now, int card, uint32_t at) {      // queue a card's lines
    float z = pymc_zoom(card);
    for (int i = 0; i < 2; i++) {
        PymLine& L = g_ln[i]; L.s = pymc_strip(card, i); L.z = z; L.start = 0; L.release = 0; L.snapped = 0; L.after = i;
        L.due = L.s < 0 ? 0 : (i == 0 ? (at ? at : 1u) : 0u);      // the second line waits for the first to be typed
        if (L.s >= 0) { L.x = g_card_x0 + 320.f - (float)PYMC_S[L.s].w * z * 0.5f; L.y = card == 0 ? 70.f : (i == 0 ? 220.f : 220.f + 38.f * z + 4.f); }
    }
    (void)now;
}
static void pym_cards(X86Context& ctx, uint8_t* base, uint32_t now) {
    for (int i = 0; i < 2; i++) {
        PymLine& L = g_ln[i];
        if (L.s < 0) continue;
        if (!L.start) {
            bool go = L.due && (int32_t)(now - L.due) >= 0;
            if (i == 1 && !L.due && g_ln[0].start && g_ln[0].shown >= PYMC_S[g_ln[0].s].n && now - g_ln[0].start >= (uint32_t)PYMC_S[g_ln[0].s].n * PYMC_MS + 150u) go = true;
            if (go) pymc_start(ctx, base, i);
            continue;
        }
        const PymStrip& S = PYMC_S[L.s];
        int want = 1 + (int)((now - L.start) / PYMC_MS); if (want > S.n) want = S.n;
        if (want > L.shown) pymc_type(ctx, base, i, want);
        if (!L.snapped && now - L.start >= 600u) { pymc_hold(base, i, true); L.snapped = 1; }
        bool last = S.card == 0 || i == 1 || pymc_strip(S.card, 1) < 0;
        if (L.shown >= S.n && !L.release && last) {
            uint32_t rel = now + (S.card == 0 ? 1500u : 2000u);
            for (int j = 0; j < 2; j++) if (g_ln[j].s >= 0) g_ln[j].release = rel;
        }
        if (L.release && (int32_t)(now - L.release) >= 0) { L.s = -1; continue; }      // let go: the fade runs out by itself
        if (L.snapped) pymc_hold(base, i, false);
    }
    if (g_fl11_lent && g_ln[0].s < 0 && g_ln[1].s < 0 && gptr(g_hudov)) {      // v93: none of ours up any more: once both slots are done, flare 11 back
        bool busy = false; for (int i = 0; i < 2; i++) { uint32_t sl = g_hudov + 4u + 24u * (uint32_t)i; busy = busy || (X86_MEM8(sl + 20u) && X86_MEM32(sl) == 11u); }
        if (!busy) pymc_flare_back(base);
    }
}
static void pym_travel(X86Context& ctx, uint8_t* base, uint32_t now, int go);
// v86: Alex: "on impact, an electricity effect on the time machine for a few seconds, then stop after the warp". From the knock into
// the tunnel until the warp, pymZap (crackling electric particles in a 4.4 x 4.4 x 5.2 m box 2.5 m up, and falling sparks) is
// started on the tunnel object itself every 0.25 s (pymZapGo, with an electric sound, the first time); the warp stops it.
static uint32_t g_zap_obj = 0, g_zap_last = 0, g_zap_mem = 0; static int g_zap_n = 0, g_zap_log = 0;
static void pym_zap_stop(X86Context& ctx, uint8_t* base) {      // each burst runs 0.3 s anyway; this stops the last ones at once
    if (!gptr(g_zap_obj) || !g_zap_mem) { g_zap_obj = 0; return; }
    for (int k = 0; k < 2; k++) {
        const char* c = k ? "pymZap" : "pymZapGo"; uint32_t i = 0; for (; c[i]; i++) X86_MEM8(g_zap_mem + i) = (uint8_t)c[i]; X86_MEM8(g_zap_mem + i) = 0;
        for (int t = 0; t < 3; t++) { uint32_t a[2] = { g_zap_mem, 0u }; uint32_t fx = gcall(ctx, base, sub_00213360, 0, g_zap_obj, a, 2); if (!gptr(fx)) break; gcall(ctx, base, 0, X86_MEM32(X86_MEM32(fx) + 0xD8u), fx, 0, 0); }
    }
    g_zap_obj = 0;
}
static void pym_zap(X86Context& ctx, uint8_t* base, uint32_t now) {
    if (!g_zap_obj) return;
    if (!g_tv_pend || !gptr(g_zap_obj)) { pym_zap_stop(ctx, base); return; }
    if (g_zap_n && now - g_zap_last < 250u) return;
    if (!g_zap_mem) { g_zap_mem = guest_malloc(ctx, base, 32u); if (!g_zap_mem) { g_zap_obj = 0; return; } }
    const char* c = g_zap_n ? "pymZap" : "pymZapGo"; uint32_t i = 0; for (; c[i]; i++) X86_MEM8(g_zap_mem + i) = (uint8_t)c[i]; X86_MEM8(g_zap_mem + i) = 0;
    uint32_t fa[3] = { g_zap_mem, 0xFFu, 0xFFu };
    uint32_t fx = gcall(ctx, base, sub_00214300, 0, g_zap_obj, fa, 3);
    if (gptr(fx)) gcall(ctx, base, 0, X86_MEM32(X86_MEM32(fx) + 0xE0u), fx, 0, 0);
    if (g_zap_log < 6 && (!g_zap_n || !gptr(fx))) { g_zap_log++; logs("tunnel: electricity on the time machine "); logx(g_zap_obj); logs(gptr(fx) ? " started\r\n" : " did NOT start (the object takes no effects?)\r\n"); flush_log(); }
    if (!gptr(fx) && g_zap_n > 2) g_zap_obj = 0;
    g_zap_n++; g_zap_last = now;
}
static void pym_travel_soon(uint32_t now, int go) {      // v84
    if (g_tv_pend) return;
    g_tv_pend = (now + PYM_WARP_DELAY_MS) | 1u; g_tv_pgo = go;
    g_tv.again = g_tv_pend + PYM_TRAVEL_AGAIN_MS;      // the tunnel stays shut meanwhile
    if (!go) g_tv.until = g_tv_pend + 60000u;          // the 30 s return is not asked for again meanwhile
    for (int i = 0; i < 2; i++) g_ln[i].s = -1;
    pymc_show_card(now, 0, now);                         // TIME TRAVEL INITIATED now (v85: typed)
    if (g_tv_log < 40) { g_tv_log++; logs(go ? "tunnel: triggered, the warp out comes in " : "tunnel: time is up, the warp home comes in "); logn(PYM_WARP_DELAY_MS); logs(" ms\r\n"); flush_log(); }
}
static void pym_travel(X86Context& ctx, uint8_t* base, uint32_t now, int go) {
    g_tv_pend = 0; pym_zap_stop(ctx, base);      // v86: the electricity stops at the warp
    g_tv_last = now ? now : 1u;      // v91
    const float* from = go ? g_tv.home : g_tv.dest; const float* to = go ? g_tv.dest : g_tv.home;
    pym_camera(base, from, to, 1);      // v59: first, while the view still equals the camera's own position (no shake yet)
    int said = 0;
    for (int i = 0; i < 4; i++) if (gptr(g_pa[i].actor) && now - g_pa[i].seen < 600u) { pym_warp(ctx, base, &g_pa[i], now, from, to); if (!said) { said = 1; pym_words(ctx, base, g_pa[i].actor, go); } }
    g_hold_until = 0; g_snapped = 0;      // v79: no screen hold (Alex: "I can see the white flashing now, please remove that")
    g_snap_until = 0;      // v82 (cut in sub_0003A590); v81: the cut is done inside the camera's update (sub_00038140); no 0x379F0 snap
    g_cw_until = now + 2500u; g_cw_last = 0;
    pymc_stop(ctx, base, 0); pymc_stop(ctx, base, 1); for (int i = 0; i < 2; i++) g_ln[i].s = -1;      // v85: the warp stops what is showing
    { int card = go ? (g_tv.destid >= 1u && g_tv.destid <= 4u ? 1 + (int)g_tv.destid : -1) : 1; if (card >= 0) pymc_show_card(now, card, now + 250u); }      // the arrival card, typed
    g_tv.away = go; g_tv.until = now + PYM_AWAY_MS; g_tv.again = now + PYM_TRAVEL_AGAIN_MS; g_tv.camfix = now + 3000u; g_tv.back = go ? 0u : now;
    if (g_tv_log < 16) { g_tv_log++; logs(go ? "tunnel: everyone sent to another place\r\n" : "tunnel: everyone brought back\r\n"); flush_log(); }
}
// v66: HOVER OBJECTS. A stage object whose model name contains "pymhover" (2099's drop ship beside the landing platform) bobs slowly
// up and down: 0.35 m each way, one rise and fall every 5 s, eased at both ends. Once a frame the step since the last frame is added
// to every copy of its position (the same search that moves a character: three floats within 8 m of the body's origin, in the
// object, its rigid body, the body's motion and what the object points at). A GUESS like the tunnel move was: if the ship does
// not move in game, roster.log's "hover: ... N values" line says how many copies were found.
static const float PYM_HOVER_AMP = 0.35f; static const uint32_t PYM_HOVER_MS = 5000u;
struct PymHover { uint32_t obj; float off, z0; };      // v91: z0 = its height when first seen (without the bob)
static PymHover g_hv[4]; static uint32_t g_hvclock = 0; static int g_hv_log = 0;
static void pym_hover(uint8_t* base, uint32_t now) {
    if (now == g_hvclock) return;
    g_hvclock = now;
    float t = (float)(now % PYM_HOVER_MS) / (float)PYM_HOVER_MS, u = t < 0.5f ? t * 2.f : 2.f - t * 2.f;
    float want = PYM_HOVER_AMP * (2.f * u * u * (3.f - 2.f * u) - 1.f);
    int k = 0;
    for (uint32_t i = 0; i < 32u && k < 4; i++) {
        if (!g_pm[i] || g_pmk[i] != 6) continue;
        uint32_t obj = g_pm[i]; float o[3];
        if (!pym_pos(base, obj, o)) { if (!gptr(obj)) g_pm[i] = 0; continue; }
        PymHover* h = &g_hv[k++];
        if (h->obj != obj) { h->obj = obj; h->off = 0.f; h->z0 = o[2];
            static int s_hp = 0; if (s_hp < 8) { s_hp++; logs("hover: object "); logx(obj); logs(" first seen at height "); logn((uint32_t)(int)(o[2] * 10.f + 100000.f)); logs(" dm (+100000)\r\n"); flush_log(); } }
        float d[3] = { 0.f, 0.f, want - h->off };
        {   // v91: Alex saw a walk-through "wall" in the lab: if the ship has dropped (or been moved) more than 3 m off its bob, it is put back
            float e = o[2] - (h->z0 + h->off);
            if (e > 3.f || e < -3.f) { d[2] = (h->z0 + want) - o[2]; static int s_hd = 0; if (s_hd < 12) { s_hd++; logs("hover: object "); logx(obj); logs(" was "); logn((uint32_t)(int)(e < 0 ? -e : e)); logs(e < 0 ? " m BELOW" : " m above"); logs(" its place: put back\r\n"); flush_log(); } }
        }
        if (d[2] < 0.002f && d[2] > -0.002f) continue;
        uint32_t rb = X86_MEM32(obj + 0x198u), m = gptr(rb) ? X86_MEM32(rb + 0x50u) : 0;
        uint32_t n = pym_shift(base, obj, 0x300u, o, 8.f, d) + pym_shift(base, rb, 0x100u, o, 8.f, d) + pym_shift(base, m, 0x140u, o, 8.f, d);
        for (uint32_t q0 = 0; q0 < 0x300u; q0 += 4u) {
            uint32_t q = X86_MEM32(obj + q0);
            if (!gptr(q) || q == rb || q == m || (q >= obj && q < obj + 0x300u)) continue;
            bool other = false;
            for (uint32_t j = 0; j < 32u; j++) other = other || q == g_pm[j];
            for (int j = 0; j < 4; j++) other = other || q == g_pa[j].actor;
            if (!other) n += pym_shift(base, q, 0x100u, o, 8.f, d);
        }
        h->off = want;
        if (g_hv_log < 6) { g_hv_log++; logs("hover: object "); logx(obj); logs(" moved, "); logn(n); logs(" values\r\n"); flush_log(); }
    }
}
// v67: FRAME-RATE LOG (Pym Lab v13 ran "atrociously"; it draws fewer triangles in 2099 than v11 did in the lab, so the cause is
// not known). On a stage with a hover object, time is cut into 4 s windows (game clock); the hover is ON in even windows and OFF in
// odd ones. Each window logs: where the first character stands (height), frames, the game-clock time, processor ticks per frame
// (rdtsc: real time whatever the game clock does), and the world batches drawn / skipped per frame.
static uint32_t g_pf_draw = 0, g_pf_skip = 0;      // v67: world batch draws let through / skipped (see pym_perf)
// v68: the time spent INSIDE each batch draw (v67's log: over a second a frame in the lab with about 80 batch draws, hover on or off;
// 20 ms a frame in the windows with 47). Per batch: ticks and calls in this window. In ODD windows every world batch whose box is
// more than 400 m above or below the camera is skipped (the places of the tunnel are stacked: none of another place is in sight).
static uint32_t g_tagseen = 0;      // v70: the world in which a place-tagged batch was seen
// v74: which place the CAMERA is at = the place marker (home = 0, pymdest<n> = n) nearest its height. v70-v73 went by the trip state,
// which was wrong after a respawn or a rematch while away ("the geometry of a stage just disappears between warps").
static float g_plz[9]; static uint32_t g_plid[9], g_pln = 0;
static int pym_campl(uint8_t* base, uint32_t view) {
    if (g_pln < 2 || !gptr(view)) return -1;
    float cz = X86_MEMF32(view + 0x38u); if (!(cz == cz)) return -1;
    int best = -1; float bd = 1e30f;
    for (uint32_t i = 0; i < g_pln; i++) { float e = cz - g_plz[i]; if (e < 0) e = -e; if (e < bd) { bd = e; best = (int)g_plid[i]; } }
    return best;
}
struct PfBatch { uint32_t b, calls; unsigned long long ticks; };
static PfBatch g_pfb[512]; static uint32_t g_pfbn = 0, g_pf_vskip = 0; static unsigned long long g_pf_bt = 0; static int g_pf_vcull = 0;
static uint32_t g_pf_t0 = 0, g_pf_frames = 0, g_pf_win = 0, g_pf_last = 0; static unsigned long long g_pf_tsc = 0; static int g_pf_log = 0, g_pf_hover = 1;
static void pym_perf(uint8_t* base, uint32_t now, uint32_t actor) {
    if (now == g_pf_last) return;
    g_pf_last = now; g_pf_frames++;
    if (!g_pf_t0 || now < g_pf_t0) { g_pf_t0 = now; g_pf_frames = 0; g_pf_tsc = __builtin_ia32_rdtsc(); g_pf_draw = g_pf_skip = 0; return; }
    if (now - g_pf_t0 < 4000u) return;
    unsigned long long t = __builtin_ia32_rdtsc(), dt = t - g_pf_tsc;
    uint32_t fr = g_pf_frames ? g_pf_frames : 1u;
    if (g_pf_log < 60) {
        g_pf_log++;
        float z = gptr(actor) ? X86_MEMF32(actor + 0x90u + 56u) : 0.f;
        logs("perf: height "); logn((uint32_t)(int)(z + 5000.f)); logs(" (+5000), hover "); logs(g_pf_hover ? "ON" : "OFF");
        logs(", "); logn(fr); logs(" frames in "); logn(now - g_pf_t0); logs(" ms of game clock, ");
        logn((uint32_t)(dt / fr / 1000ull)); logs(" k ticks a frame, batches a frame drawn "); logn(g_pf_draw / fr); logs(" skipped "); logn(g_pf_skip / fr);
        logs("; other places' batches skipped "); logn(g_pf_vskip / fr); logs(" a frame; inside batch draws "); logn((uint32_t)(g_pf_bt / fr / 1000ull)); logs(" k ticks a frame\r\n");
        for (int r = 0; r < 6; r++) {      // the six slowest batches of the window
            uint32_t best = 0xFFFFFFFFu;
            for (uint32_t i = 0; i < g_pfbn; i++) if (g_pfb[i].calls && (best == 0xFFFFFFFFu || g_pfb[i].ticks > g_pfb[best].ticks)) best = i;
            if (best == 0xFFFFFFFFu || !g_pfb[best].ticks) break;
            uint32_t b = g_pfb[best].b;
            logs("perf:   batch "); logx(b); logs(" "); logn((uint32_t)(g_pfb[best].ticks / g_pfb[best].calls / 1000ull)); logs(" k ticks a call, "); logn(g_pfb[best].calls); logs(" calls, box (+10000)");
            if (gptr(b)) for (uint32_t k = 0; k < 8u; k++) { if ((k & 3u) == 3u) continue; logs(" "); logn((uint32_t)(int)(X86_MEMF32(b + 0x20u + 4u * k) + 10000.f)); }
            if (gptr(b)) { logs(" head"); for (uint32_t k = 0; k < 8u; k++) { logs(" "); logx(X86_MEM32(b + 4u * k)); } }
            logs("\r\n"); g_pfb[best].calls = 0;
        }
        flush_log();
    }
    g_pf_win++; g_pf_hover = 1;
    g_pf_t0 = now; g_pf_frames = 0; g_pf_tsc = t; g_pf_draw = g_pf_skip = 0; g_pfbn = 0; g_pf_vskip = 0; g_pf_bt = 0;
}
// v96: Alex: "Can we add things like neon and glow? Also dynamic moving lighting for flames" / "Do all the stuff that's possible".
// (1) EFFECT MARKERS: a stage object whose model name has "pymfx_fire" gets the controller pymFire (flames, smoke, a flickering
// dynamic light, a halo), "pymfx_fproj" gets pymFireProj (the flames' light PROJECTED onto the scene, turning slowly so it moves).
// These effects have no duration (they run until stopped); every 2 s each marker is checked (effect find) and started again when
// its effect is gone (a new round, a rematch).
// v101: keep the small lights going (see tl_add). Off switch: mods\turlin_no_small_lights.txt.
static uint32_t g_tl_mem = 0, g_tl_last = 0; static int g_tl_slog = 0;
static void tl_tick(X86Context& ctx, uint8_t* base, uint32_t now) {
    if (g_tl_off < 0) { char p[700]; path(p, "mods\\turlin_no_small_lights.txt"); g_tl_off = GetFileAttributesA(p) != 0xFFFFFFFFu; }
    if (g_tl_off || !g_tln) return;
    if (g_tl_last && now >= g_tl_last && now - g_tl_last < 2000u) return;
    g_tl_last = now ? now : 1u;
    if (!g_tl_mem) { g_tl_mem = guest_malloc(ctx, base, 32u); if (!g_tl_mem) return; }
    uint32_t started = 0, failed = 0;
    for (uint32_t i = 0; i < g_tln; i++) {
        uint32_t obj = g_tl[i]; if (!obj || !gptr(obj)) continue;
        { uint32_t md = sh_model(base, obj); char nm[48]; nm[0] = 0; if (gptr(md)) sh_name(base, md, nm);
          if (!sh_has(nm, "turlight_")) { g_tl[i] = 0; continue; } }      // gone (another stage, the object freed): off the list
        const char* c = g_tlw[i]; uint32_t k = 0; for (; c[k] && k < 30u; k++) X86_MEM8(g_tl_mem + k) = (uint8_t)c[k]; X86_MEM8(g_tl_mem + k) = 0;
        uint32_t fa2[2] = { g_tl_mem, 0u }; uint32_t have = gcall(ctx, base, sub_00213360, 0, obj, fa2, 2);
        if (gptr(have)) continue;
        uint32_t fa[3] = { g_tl_mem, 0xFFu, 0xFFu };
        uint32_t fx = gcall(ctx, base, sub_00214300, 0, obj, fa, 3);
        if (gptr(fx)) { gcall(ctx, base, 0, X86_MEM32(X86_MEM32(fx) + 0xE0u), fx, 0, 0); started++; } else failed++;
    }
    if ((started || failed) && g_tl_slog < 12) { g_tl_slog++; logs("small lights: "); logn(started); logs(" started, "); logn(failed); logs(" did NOT start (of "); logn(g_tln); logs(" markers)\r\n"); flush_log(); }
}
static uint32_t g_fx_mem = 0, g_fx_last = 0; static int g_fx_log = 0;
static void pym_fx(X86Context& ctx, uint8_t* base, uint32_t now) {
    if (g_fx_last && now >= g_fx_last && now - g_fx_last < 2000u) return;
    g_fx_last = now ? now : 1u;
    if (!g_fx_mem) { g_fx_mem = guest_malloc(ctx, base, 32u); if (!g_fx_mem) return; }
    for (uint32_t i = 0; i < 32u; i++) {
        if (!g_pm[i] || g_pmk[i] != 7 || !g_pmid[i]) continue;
        uint32_t obj = g_pm[i]; if (!gptr(obj)) continue;
        const char* c = g_pmid[i] == 2 ? "pymFireProj" : "pymFire"; uint32_t k = 0; for (; c[k]; k++) X86_MEM8(g_fx_mem + k) = (uint8_t)c[k]; X86_MEM8(g_fx_mem + k) = 0;
        uint32_t fa2[2] = { g_fx_mem, 0u }; uint32_t have = gcall(ctx, base, sub_00213360, 0, obj, fa2, 2);
        if (gptr(have)) continue;
        uint32_t fa[3] = { g_fx_mem, 0xFFu, 0xFFu };
        uint32_t fx = gcall(ctx, base, sub_00214300, 0, obj, fa, 3);
        if (gptr(fx)) gcall(ctx, base, 0, X86_MEM32(X86_MEM32(fx) + 0xE0u), fx, 0, 0);
        if (g_fx_log < 24) { g_fx_log++; logs("effects: "); logs(c); logs(gptr(fx) ? " started on object " : " did NOT start on object "); logx(obj); logs("\r\n"); flush_log(); }
    }
}
// (2) FIGHTER LIGHT PER PLACE: fighters and objects are lit by the slot's light map (.ncl: light sets of an ambient colour + four
// directional lights; the PymTech Lab had the Daily Bugle's outdoor NIGHT sets). Loaded at [0x4A4510 + [0x4A450C] * 6448]: +36 the
// sets (160 bytes each: +4 ambient BGRA, +16 four lights of (pitch, 0, yaw, 1) + (r, g, b, 1) floats 0..255, +144 kind: 2 = the 4th
// is a point light), +40 how many. On the PymTech Lab every set gets the light of the place the fighters are in (the place marker
// nearest the first fighter's height, held 0.3 s): the lab = cool white from above, the Quantum Realm = violet and cyan, 2099 =
// neon cyan and magenta, 1922 = cold moonlight and a warm lamp, 1871 = low warm sun and blue sky. The game's own sets are kept and
// put back when another stage is played. Off switch: mods\turlin_no_place_light.txt.
// v97: Alex on v96: "the lighting is making characters look 'glazed' in the lighting color ... use a better method based on color
// and geometry". v96's sets were four strongly coloured lights from all sides (violet 175,95,255 etc.): every face, and the
// character shader's shiny highlight, took the place's colour. Now each place is lit the way the stock sets light a scene: ONE strong,
// nearly white KEY (only a 10-25 % tint of the place's main light), a FILL from the other side in the colour of the place's own
// surfaces (measured from the stage: area-weighted texture x baked light within 60 m of the fight - lab 84,75,63; QR 64,51,52;
// 2099 69,57,56; 1922 51,49,53; 1871 178,163,140) at under half the key, a dim ACCENT from the side that carries the place's colour
// (it only shows on the faces turned that way), a faint light from above, and a low ambient - so shapes read by their shading and
// the costume keeps its own colours. Directions follow the stock Daily Bugle sets (key pitch -40 yaw 60, fill from yaw -120).
struct PymLt { uint8_t amb[3]; float l[4][5]; };      // ambient r g b; lights: pitch, yaw, r, g, b (0..255)
static const PymLt PYM_LT[5] = {
    { {30,28,26},  { {-40.f,  60.f, 215.f,212.f,205.f}, {-25.f,-120.f,  95.f, 88.f, 78.f}, {-10.f, 170.f,  60.f, 82.f, 92.f}, {-80.f,   0.f, 45.f,45.f,50.f} } },   // lab: cool white lamps, warm-grey walls, a little teal from the screens
    { {28,22,32},  { {-40.f,  60.f, 205.f,195.f,222.f}, {-25.f,-120.f,  92.f, 80.f, 88.f}, {-10.f, 170.f, 105.f, 72.f,140.f}, {-80.f,   0.f, 40.f,35.f,55.f} } },   // Quantum Realm: faint lavender key, violet accent
    { {24,24,30},  { {-40.f,  60.f, 200.f,208.f,218.f}, {-25.f,-120.f,  85.f, 76.f, 80.f}, {-10.f, 170.f,  60.f,128.f,148.f}, {-80.f,   0.f, 62.f,45.f,66.f} } },   // 2099: cool white key, cyan accent, a magenta glow from above
    { {20,20,24},  { {-40.f,  60.f, 165.f,174.f,198.f}, {-25.f,-120.f,  70.f, 68.f, 72.f}, {-10.f, 170.f, 128.f,100.f, 62.f}, {-80.f,   0.f, 35.f,38.f,48.f} } },   // 1922: moonlight key, grey fill, a warm lamp from the side
    { {45,40,34},  { {-40.f,  60.f, 235.f,212.f,172.f}, {-25.f,-120.f, 128.f,117.f,100.f}, {-10.f, 170.f,  70.f, 88.f,118.f}, {-80.f,   0.f, 58.f,60.f,68.f} } },   // 1871: warm sun key, sand bounce, blue sky accent
};
static uint8_t g_lt_orig[256u * 160u]; static uint32_t g_lt_sets = 0, g_lt_n = 0; static int g_lt_place = -1, g_lt_want = -1, g_lt_off = -1, g_lt_log = 0; static uint32_t g_lt_since = 0;
static void pym_lt_write(uint8_t* base, uint32_t sets, uint32_t n, int pl) {
    const PymLt& L = PYM_LT[pl];
    for (uint32_t k = 0; k < n; k++) {
        uint32_t q = sets + 160u * k;
        X86_MEM8(q + 4u) = L.amb[2]; X86_MEM8(q + 5u) = L.amb[1]; X86_MEM8(q + 6u) = L.amb[0]; X86_MEM8(q + 7u) = 255u;
        bool pt = X86_MEM32(q + 144u) == 2u;
        // v120: a fighter is given light 0 x 0.6 (turned with the camera), light 3 and light 2 of a set - never light 1
        // (sub_000231C0) - and the stock sets keep their strong key in light 3. So: slot 3 = the place's KEY, slot 0 = its fill
        // (x 1.5, it is cut to 0.6), slot 2 = its accent, slot 1 = its top light; directions = the stock Daily Bugle set 0's.
        static const int SRC[4] = { 1, 3, 2, 0 }; static const float DIR[4][2] = { {-39.3f,-171.7f}, {-62.0f,-136.8f}, {-30.0f,-35.3f}, {-53.8f,72.9f} };
        for (uint32_t i = 0; i < 4u; i++) {
            uint32_t a = q + 16u + 32u * i; const float* l = L.l[SRC[i]]; float k = i == 0u ? 1.5f : 1.f;
            if (i == 3u && pt) { for (uint32_t c = 0; c < 3u; c++) X86_MEMF32(a + 16u + 4u * c) = 0.f; continue; }      // a point light: off
            X86_MEMF32(a) = DIR[i][0]; X86_MEMF32(a + 4u) = 0.f; X86_MEMF32(a + 8u) = DIR[i][1]; X86_MEMF32(a + 12u) = 1.f;
            X86_MEMF32(a + 16u) = l[2] * k; X86_MEMF32(a + 20u) = l[3] * k; X86_MEMF32(a + 24u) = l[4] * k; X86_MEMF32(a + 28u) = 1.f;
        }
    }
}
// v98: Alex: "I want to overhaul the entire game's lighting engine, not just for the PymTech Lab". Step 1, EVERY stage: when a
// stage's light map is loaded, each of its light sets is rebalanced the way v97 lights the PymTech Lab, keeping the stage's own
// directions and colours (its mood): the brightest light = the KEY keeps its brightness but only 35 % of its colour saturation;
// the other lights keep 55 % of theirs and are held under 55 % of the key (so one side of a body is lit, the other in shade);
// the ambient keeps 50 % of its saturation and at most 30 % of the key; key + ambient stay under 235 (no washed-out 'glaze').
// Point lights are left alone. Done once per load (a checksum of what was written tells a new load from ours). Off switch:
// mods\turlin_no_light_rebalance.txt (the PymTech Lab's place light has its own switch).
static uint32_t g_rb_sets = 0, g_rb_n = 0, g_rb_sum = 0; static int g_rb_off = -1, g_rb_log = 0;
static uint32_t pym_rb_sum(uint8_t* base, uint32_t sets) { uint32_t c = 0; for (uint32_t b = 0; b < 160u; b++) c = c * 31u + X86_MEM8(sets + b); return c; }
static void pym_rebalance(uint8_t* base) {
    if (g_rb_off < 0) { char p[700]; path(p, "mods\\turlin_no_light_rebalance.txt"); g_rb_off = GetFileAttributesA(p) != 0xFFFFFFFFu; }
    if (g_rb_off) return;
    uint32_t lm = 0x4A4510u + X86_MEM32(0x4A450Cu) * 6448u, sets = X86_MEM32(lm + 36u), n = X86_MEM32(lm + 40u);
    if (!gptr(sets) || n < 1u || n > 256u) return;
    if (sets == g_rb_sets && n == g_rb_n && pym_rb_sum(base, sets) == g_rb_sum) return;      // already ours
    for (uint32_t k = 0; k < n; k++) {
        uint32_t q = sets + 160u * k; bool pt = X86_MEM32(q + 144u) == 2u; uint32_t nl = pt ? 3u : 4u;
        float c[4][3], lu[4]; int key = 0;
        for (uint32_t i = 0; i < nl; i++) {
            for (uint32_t j = 0; j < 3u; j++) { float v = X86_MEMF32(q + 32u + 32u * i + 4u * j); c[i][j] = (v == v && v >= 0.f && v < 1000.f) ? v : 0.f; }
            lu[i] = 0.30f * c[i][0] + 0.59f * c[i][1] + 0.11f * c[i][2]; if (lu[i] > lu[key]) key = (int)i;
        }
        float kl = lu[key]; if (kl < 1.f) continue;
        for (uint32_t i = 0; i < nl; i++) {
            float keep = (int)i == key ? 0.35f : 0.55f, sc = 1.f;
            if ((int)i != key && lu[i] > 0.55f * kl) sc = 0.55f * kl / lu[i];
            for (uint32_t j = 0; j < 3u; j++) X86_MEMF32(q + 32u + 32u * i + 4u * j) = (lu[i] + (c[i][j] - lu[i]) * keep) * sc;
        }
        float a[3] = { (float)X86_MEM8(q + 6u), (float)X86_MEM8(q + 5u), (float)X86_MEM8(q + 4u) };      // BGRA -> r g b
        float al = 0.30f * a[0] + 0.59f * a[1] + 0.11f * a[2], asc = al > 0.30f * kl ? 0.30f * kl / al : 1.f;
        for (int j = 0; j < 3; j++) { float v = (al + (a[j] - al) * 0.5f) * asc; a[j] = v < 0.f ? 0.f : v > 255.f ? 255.f : v; }
        X86_MEM8(q + 6u) = (uint8_t)a[0]; X86_MEM8(q + 5u) = (uint8_t)a[1]; X86_MEM8(q + 4u) = (uint8_t)a[2];
        float tot = kl + 0.30f * a[0] + 0.59f * a[1] + 0.11f * a[2];
        if (tot > 235.f) { float f = (235.f - (tot - kl)) / kl; if (f < 0.5f) f = 0.5f; for (uint32_t j = 0; j < 3u; j++) X86_MEMF32(q + 32u + 32u * key + 4u * j) *= f; }
    }
    g_rb_sets = sets; g_rb_n = n; g_rb_sum = pym_rb_sum(base, sets);
    if (g_rb_log < 40) { g_rb_log++; logs("light rebalance: "); logn(n); logs(" light sets of this stage rebalanced (one key, softer fills, no colour wash)\r\n"); flush_log(); }
}
// v116: Alex (Church, own light map in): "look how black everything still is. The benches, the statue, the upstairs platforms".
// Each object's light (sub_00027CD0) comes from the light-map triangle under it (sub_00026F60 -> sub_00026670, cached per object
// at +316 / +332); when that lookup finds NO triangle, or no light map is loaded, the game copies a DEFAULT light set (0x47EFD0,
// 160 bytes) into the working set (0x47EF30) - and that default is all zero: ambient 0, four lights at 0 = pitch black. So every
// object whose lookup fails is drawn as a black silhouette, whatever the light map says. Now the default is the current light
// map's set 0 (after the rebalance / place light), kept in step every frame: a failed lookup gets the stage's main light.
// Off switch: mods\turlin_no_light_default.txt.
static int g_ld_off = -1, g_ld_log = 0; static uint32_t g_ld_sum = 0;
static void light_default(uint8_t* base) {
    if (g_ld_off < 0) { char p[700]; path(p, "mods\\turlin_no_light_default.txt"); g_ld_off = GetFileAttributesA(p) != 0xFFFFFFFFu; }
    if (g_ld_off) return;
    uint32_t lm = 0x4A4510u + X86_MEM32(0x4A450Cu) * 6448u, sets = X86_MEM32(lm + 36u), n = X86_MEM32(lm + 40u);
    if (!gptr(sets) || n < 1u || n > 256u) return;
    uint32_t sum = 0; for (uint32_t b = 0; b < 160u; b++) sum = sum * 31u + X86_MEM8(sets + b);
    if (sum == g_ld_sum && X86_MEM8(0x47EFD0u + 4u) == X86_MEM8(sets + 4u)) return;
    for (uint32_t b = 0; b < 160u; b += 4) X86_MEM32(0x47EFD0u + b) = X86_MEM32(sets + b);
    g_ld_sum = sum;
    if (g_ld_log < 20) { g_ld_log++; logs("light default: objects outside the light map now take its set 0 (ambient "); logn(X86_MEM8(sets + 6u)); logs(","); logn(X86_MEM8(sets + 5u)); logs(","); logn(X86_MEM8(sets + 4u)); logs(") instead of black\r\n"); flush_log(); }
}
static void pym_light(uint8_t* base, uint32_t now, uint32_t actor, bool here) {
    if (g_lt_off < 0) { char p[700]; path(p, "mods\\turlin_no_place_light.txt"); g_lt_off = GetFileAttributesA(p) != 0xFFFFFFFFu; }
    if (g_lt_off) return;
    uint32_t lm = 0x4A4510u + X86_MEM32(0x4A450Cu) * 6448u, sets = X86_MEM32(lm + 36u), n = X86_MEM32(lm + 40u);
    bool ok = gptr(sets) && n >= 1u && n <= 256u;
    if (g_lt_sets && (!here || !ok || sets != g_lt_sets || n != g_lt_n)) {      // left the stage (or the map was loaded again): put the game's sets back
        if (ok && sets == g_lt_sets && n == g_lt_n && g_lt_place >= 0) {
            bool ours = X86_MEMF32(sets + 16u + 16u) == PYM_LT[g_lt_place].l[1][2] * 1.5f;      // still what we wrote (not a fresh file at the same address)
            if (ours) for (uint32_t b = 0; b < n * 160u; b++) X86_MEM8(sets + b) = g_lt_orig[b];
            if (g_lt_log < 30) { g_lt_log++; logs(ours ? "place light: the game's light sets put back\r\n" : "place light: the light map was loaded again\r\n"); flush_log(); }
        }
        g_lt_sets = 0; g_lt_n = 0; g_lt_place = -1;
    }
    if (!here || !ok || g_pln < 2) return;
    float z = X86_MEMF32(actor + 0x90u + 56u); if (!(z == z)) return;
    int best = -1; float bd = 1e30f;
    for (uint32_t i = 0; i < g_pln; i++) { float e = z - g_plz[i]; if (e < 0) e = -e; if (e < bd) { bd = e; best = (int)g_plid[i]; } }
    if (best < 0 || best > 4) return;
    if (best != g_lt_want) { g_lt_want = best; g_lt_since = now; }
    if (best == g_lt_place || (g_lt_place >= 0 && now - g_lt_since < 300u)) return;
    if (!g_lt_sets) { for (uint32_t b = 0; b < n * 160u; b++) g_lt_orig[b] = X86_MEM8(sets + b); g_lt_sets = sets; g_lt_n = n; }
    pym_lt_write(base, sets, n, best); g_lt_place = best;
    if (g_lt_log < 30) { g_lt_log++; logs("place light: "); logn(n); logs(" light sets set to place "); logn((uint32_t)best); logs("\r\n"); flush_log(); }
}
// v190: a stage with no size objects never restarted the list, so the last stage's freed objects stayed on it and pym_fx's effect find read freed memory (the Wrestling Arena crash after another stage)
static uint32_t g_pm_pruned = 0;
static void pm_prune(uint8_t* base, uint32_t now) {
    if (now == g_pm_pruned) return; g_pm_pruned = now;
    static const char* TAG[8] = { "", "pymgrow", "pymshrink", "pymtunnel", "pymhome", "pymdest", "pymhover", "pymfx_" };
    for (uint32_t i = 0; i < 32u; i++) {
        uint32_t o = g_pm[i]; if (!o) continue;
        bool live = gptr(o) && !so_dead_ptr(base, o) && g_pmk[i] < 8;
        if (live) { char nm[48]; nm[0] = 0; uint32_t md = sh_model(base, o); if (gptr(md)) sh_name(base, md, nm); live = sh_has(nm, TAG[g_pmk[i]]); }
        if (!live) { if (g_zap_obj == o) g_zap_obj = 0; g_pm[i] = 0; g_pmk[i] = 0; g_pmid[i] = 0; }
    }
}
static void pym_tick(X86Context& ctx, uint8_t* base, uint32_t actor) {
    if (gptr(actor)) { uint8_t k0 = X86_MEM8(actor + 0x10u); if (k0 == 0 || k0 == 7) wc_note(actor, X86_MEM32(CLOCK)); }      // v189: the fighters, for the wall cut
    if (!gptr(actor) || !g_zmem) return;
    uint8_t kind = X86_MEM8(actor + 0x10u);
    if (kind != 0 && kind != 7) return;
    tl_tick(ctx, base, X86_MEM32(CLOCK));      // v101 small lights
    if (g_pym_off < 0) { char p[700]; path(p, "mods\\turlin_no_size_objects.txt"); g_pym_off = GetFileAttributesA(p) != 0xFFFFFFFFu; }
    if (g_pym_off) return;
    uint32_t now = X86_MEM32(CLOCK); PymA* a = 0; int old = 0;
    pm_prune(base, now);
    { bool hv = false; for (uint32_t i = 0; i < 32u; i++) hv = hv || (g_pm[i] && g_pmk[i] == 6); if (hv) pym_perf(base, now, actor); }
    if (g_pf_hover) pym_hover(base, now);
    {   // v74: the places' heights for the drawing (pym_campl)
        uint32_t n = 0; float q[3];
        for (uint32_t i = 0; i < 32u && n < 9u; i++) if (g_pm[i] && (g_pmk[i] == 4 || g_pmk[i] == 5) && pym_pos(base, g_pm[i], q)) { g_plz[n] = q[2]; g_plid[n] = g_pmk[i] == 4 ? 0u : g_pmid[i]; n++; }
        g_pln = n;
    }
    pym_snap(ctx, base, now);
    pym_cards(ctx, base, now);      // v83
    pym_zap(ctx, base, now);        // v86
    pym_fx(ctx, base, now);         // v96
    { bool ph = pym_here(base, now); if (!ph) pym_rebalance(base); pym_light(base, now, actor, ph); light_default(base); }      // v116: no black fallback      // v96 place light, v98 every other stage rebalanced
    pym_hold(ctx, base, actor, now);
    for (int i = 0; i < 4; i++) { if (g_pa[i].actor == actor) a = &g_pa[i]; if (g_pa[i].seen < g_pa[old].seen) old = i; }
    float hp = X86_MEMF32(actor + 0x32Cu);
    if (!a || now - a->seen > 2000u) {      // new here (or back after a long gap: another match): start clean
        if (!a) a = &g_pa[old];
        a->actor = actor; a->hp = hp; a->hurt = 0; a->until = 0; a->again = 0; a->fix = 0; a->resp = 0;
        g_tv.away = 0;      // another match: nobody is away
        // v72: a REMATCH starts the game clock again from about 0, but the tunnel's "not again before" time (and the 30 s, the camera
        // and view watches) were left at the old clock's values: the tunnel stayed shut for as long as the first match had run
        g_tv_pend = 0; g_ln[0].s = g_ln[1].s = -1;      // v84 / v85
        if (g_tv.again || g_tv.until) { g_tv.again = 0; g_tv.until = 0; g_tv.camfix = 0; g_vwuntil = 0; g_tv.back = 0;
            logs("tunnel: a new match (or the clock started again): the tunnel's timers are reset\r\n"); flush_log(); }
    }
    a->seen = now;
    if (g_tv.back && now - g_tv.back < 8000u) {      // v72: "warping back to the lab kills us both multiple times": where are they, how is their health
        static uint32_t s_bl[4], s_bfor = 0; static int s_bn = 0; int k = (int)(a - g_pa); if (s_bfor != g_tv.back) { s_bfor = g_tv.back; s_bn = 0; }
        if (now - s_bl[k] >= 500u && s_bn < 80) { s_bl[k] = now; s_bn++;
            logs("tunnel: after the trip back, actor "); logn(actor); logs(" at "); logn((uint32_t)(int)(X86_MEMF32(actor + 0x90u + 48u) * 10.f + 10000.f)); logs(","); logn((uint32_t)(int)(X86_MEMF32(actor + 0x90u + 52u) * 10.f + 10000.f)); logs(","); logn((uint32_t)(int)(X86_MEMF32(actor + 0x90u + 56u) * 10.f + 10000.f)); logs(" dm (+10000), health "); logn((uint32_t)(int)(hp * 10.f + 0.5f)); logs(" /10\r\n"); flush_log(); }
    }
    // v179: Alex: "the Pymtech lab still does that thing where it kills you over and over after warping back to the Lab". A fighter
    // that comes back to life (health from 0 or less to over 50) is watched for 10 s like after a trip; any drop of more than 40 at
    // once on the PymTech Lab is logged with where the fighter is.
    if (a->hp <= 0.f && hp > 50.f) { a->resp = now ? now : 1u;
        static int s_rs = 0; if (s_rs < 40 && g_pln) { s_rs++; logs("tunnel: actor "); logn(actor); logs(" back to life ("); logn((uint32_t)(int)(hp * 10.f + 0.5f)); logs(" /10) at z "); logn((uint32_t)(int)(X86_MEMF32(actor + 0x90u + 56u) * 10.f + 10000.f)); logs(" dm (+10000)\r\n"); flush_log(); } }
    if (g_pln && hp < a->hp - 40.f) {
        static int s_bd = 0;
        if (s_bd < 60) { s_bd++; logs("tunnel: actor "); logn(actor); logs(" health "); logn((uint32_t)(int)(a->hp * 10.f + 10000.f)); logs(" -> "); logn((uint32_t)(int)(hp * 10.f + 10000.f)); logs(" (/10, +10000) at once at "); logn((uint32_t)(int)(X86_MEMF32(actor + 0x90u + 48u) * 10.f + 10000.f)); logs(","); logn((uint32_t)(int)(X86_MEMF32(actor + 0x90u + 52u) * 10.f + 10000.f)); logs(","); logn((uint32_t)(int)(X86_MEMF32(actor + 0x90u + 56u) * 10.f + 10000.f));
            logs(" dm (+10000); away "); logn((uint32_t)g_tv.away); logs(", ms since back "); logn(g_tv.back ? now - g_tv.back : 0u); logs(", since back to life "); logn(a->resp ? now - a->resp : 0u); logs("\r\n"); flush_log(); }
    }
    // v73: and should a fighter still lose more than 60 health at once in the 10 s after any trip, that drop is undone (logged)
    if (g_tv.camfix || (g_tv.back && now - g_tv.back < 10000u) || (g_tv.away && now - (g_tv.until - PYM_AWAY_MS) < 10000u) || (a->resp && now - a->resp < 10000u)) {
        if (hp < a->hp - 60.f && a->hp > 0.f) {
            static int s_gl = 0;
            if (s_gl < 20) { s_gl++; logs("tunnel: actor "); logn(actor); logs(" lost "); logn((uint32_t)(int)(a->hp - hp)); logs(" health at once just after a trip: undone\r\n"); flush_log(); }
            X86_MEMF32(actor + 0x32Cu) = a->hp; hp = a->hp;
        }
    }
    if (hp < a->hp - 0.01f) a->hurt = now;
    a->hp = hp;
    if (!seen_now(ctx, base, actor)) ease(ctx, base, actor);      // a computer's character has no input to ease its size (z_update does a human's)
    if (a->until && now >= a->until) {
        a->until = 0;
        ZSize* r = size_of(ctx, base, actor, 0);
        if (r) { float d = r->now - 1.f; r->rate = (d < 0 ? -d : d) * 2.f; if (r->rate < 0.2f) r->rate = 0.2f; r->target = 1.f; }
        if (g_pym_log < 24) { g_pym_log++; logs("size objects: actor "); logn(actor); logs(" back to its own size\r\n"); flush_log(); }
    }
    // v91: Alex: "if a finisher or death happens in another time besides the present day lab, we need to make sure the time machine
    // doesn't try to bring us back to present day, since when the next round starts, we're already there" (the freeze). A trip only
    // happens while every fighter is still at the height it leaves from (within 40 m); when away and every fighter is back at the
    // lab's height without a trip (the game put them there for a new round), the trip is over: no warp home, timers cleared.
    {
        float hz = g_tv.home[2], dz = g_tv.dest[2]; int n = 0, athome = 0, atdest = 0;
        for (int i = 0; i < 4; i++) if (gptr(g_pa[i].actor) && now - g_pa[i].seen < 600u) {
            float z = X86_MEMF32(g_pa[i].actor + 0x90u + 56u); n++;
            if (z - hz < 40.f && z - hz > -40.f) athome++;
            if (z - dz < 40.f && z - dz > -40.f) atdest++;
        }
        static uint32_t s_home_since = 0; static int s_rl = 0;
        if (g_tv.away && n && athome == n && atdest == 0) {
            if (!s_home_since) s_home_since = now ? now : 1u;
            if (now - s_home_since > 400u) {
                g_tv.away = 0; g_tv.until = 0; g_tv_pend = 0; g_zap_obj = 0; g_ln[0].s = g_ln[1].s = -1; g_tv.back = now ? now : 1u;      // v179: watched like a trip back
                // v93: flare 11 goes back from pym_cards once neither slot shows ours
                if (s_rl < 20) { s_rl++; logs("tunnel: everyone is back in the lab without a trip (a new round): the trip is over, no warp home\r\n"); flush_log(); }
                s_home_since = 0;
            }
        } else s_home_since = 0;
        if (g_tv_pend && n && (g_tv_pgo ? athome : atdest) < n) {
            g_tv_pend = 0; g_zap_obj = 0;
            if (!g_tv_pgo) { g_tv.away = 0; g_tv.until = 0; }
            if (s_rl < 20) { s_rl++; logs("tunnel: the waiting warp is called off: not everyone is where it leaves from any more\r\n"); flush_log(); }
        }
    }
    if (g_tv_pend && (int32_t)(now - g_tv_pend) >= 0) pym_travel(ctx, base, now, g_tv_pgo);      // v84: the delayed warp
    else if (g_tv_pend && g_tv_pend - now > PYM_WARP_DELAY_MS + 1000u) g_tv_pend = 0;     // the clock went back (a new match)
    if (g_tv.away && now >= g_tv.until && !g_tv_pend) pym_travel_soon(now, 0);      // v55: the 30 s are over (v84: after the delay)
    if (a->fix && now < a->fix) {      // v56: still being dragged there? shift it again from where it is now
        float c[3] = { X86_MEMF32(actor + 0x90u + 48u), X86_MEMF32(actor + 0x90u + 52u), X86_MEMF32(actor + 0x90u + 56u) };
        float e[3] = { a->tgt[0] - c[0], a->tgt[1] - c[1], a->tgt[2] - c[2] };
        if (sh_ok(c[0]) && sh_ok(c[1]) && sh_ok(c[2]) && e[0] * e[0] + e[1] * e[1] + e[2] * e[2] > 64.f) {
            uint32_t n = pym_shift_actor(base, actor, c, e);
            if (g_tv_log < 40) { g_tv_log++; logs("tunnel: actor "); logn(actor); logs(" was not there yet, "); logn(n); logs(" more values shifted\r\n"); flush_log(); }
        }
    } else a->fix = 0;
    // v65: nobody falls out of the place they were sent to. A tracked character more than 1.2 m under that place's floor marker (while
    // away, or in the 6 s after coming home) is put back over its middle.
    if (g_tv.away || now < g_tv.again) {
        const float* fl = g_tv.away ? g_tv.dest : g_tv.home;
        float c[3] = { X86_MEMF32(actor + 0x90u + 48u), X86_MEMF32(actor + 0x90u + 52u), X86_MEMF32(actor + 0x90u + 56u) };
        if (sh_ok(c[0]) && sh_ok(c[1]) && sh_ok(c[2]) && c[2] < fl[2] - 1.2f && c[2] > fl[2] - 60.f && !(a->fix && now < a->fix)) {
            float e[3] = { fl[0] - c[0], fl[1] - c[1], fl[2] + 1.2f - c[2] };
            uint32_t n = pym_shift_actor(base, actor, c, e);
            if (g_fall_log < 12) { g_fall_log++; logs("tunnel: actor "); logn(actor); logs(" was falling out of the place, put back ("); logn(n); logs(" values)\r\n"); flush_log(); }
        }
    }
    if (g_vwuntil && now < g_vwuntil) pym_view_watch(base, now); else g_vwuntil = 0;
    if (g_tv.camfix && now < g_tv.camfix) pym_camera(base, g_tv.away ? g_tv.home : g_tv.dest, g_tv.away ? g_tv.dest : g_tv.home, 0); else g_tv.camfix = 0;
    if (!g_pmn || !a->hurt || now - a->hurt > PYM_HURT_MS || now < a->again) return;
    float px = X86_MEMF32(actor + 0x90u + 48u), py = X86_MEMF32(actor + 0x90u + 52u), pz = X86_MEMF32(actor + 0x90u + 56u);
    for (uint32_t i = 0; i < 32u; i++) {
        float o[3];
        if (!g_pm[i]) continue;
        if (!pym_pos(base, g_pm[i], o)) { if (!gptr(g_pm[i])) g_pm[i] = 0; continue; }
        float dx = px - o[0], dy = py - o[1], dz = pz - o[2];
        if (g_pmk[i] >= 4) continue;
        if (g_pmk[i] == 3) {      // v55: the tunnel
            if (g_tv.away || now < g_tv.again || dx * dx + dy * dy > PYM_TUNNEL_REACH * PYM_TUNNEL_REACH || dz > 4.f || dz < -4.f) continue;
            float h[3], dd[8][3]; uint32_t nd = 0, di[8]; bool hh = false;
            for (uint32_t j = 0; j < 32u; j++) {
                float q[3]; if (!g_pm[j] || !pym_pos(base, g_pm[j], q)) continue;
                if (g_pmk[j] == 4) { h[0] = q[0]; h[1] = q[1]; h[2] = q[2]; hh = true; }
                if (g_pmk[j] == 5 && nd < 8u) { dd[nd][0] = q[0]; dd[nd][1] = q[1]; dd[nd][2] = q[2]; di[nd] = g_pmid[j]; nd++; }
            }
            if (!hh || !nd) { if (g_tv_log < 16) { g_tv_log++; logs("tunnel: no home or no destination object in this stage\r\n"); flush_log(); } continue; }
            // v90: Alex: "the time machine loves doing multiple eras in a row. While keeping it random, can we also make sure it cycles
            // through all the time periods before repeating?" = a shuffle bag: a random place among those not yet visited this round;
            // when all have been visited a new round starts, never with the place just visited (unless it is the only one).
            static uint32_t s_used = 0, s_last = 0;
            uint32_t cand[8], nc = 0;
            for (uint32_t j = 0; j < nd; j++) if (!(s_used & (1u << (di[j] & 31u)))) cand[nc++] = j;
            if (!nc) { s_used = 0; for (uint32_t j = 0; j < nd; j++) if (di[j] != s_last || nd == 1u) cand[nc++] = j; }
            if (!nc) for (uint32_t j = 0; j < nd; j++) cand[nc++] = j;
            uint32_t r = (uint32_t)((sh_rnd() + 1.f) * 0.5f * (float)nc); if (r >= nc) r = nc - 1u;
            uint32_t pick = cand[r]; s_used |= 1u << (di[pick] & 31u); s_last = di[pick];
            if (g_tv_log < 40) { g_tv_log++; logs("tunnel: place "); logn(di[pick]); logs(" picked from "); logn(nc); logs(" not yet visited this round\r\n"); flush_log(); }
            for (int k = 0; k < 3; k++) { g_tv.home[k] = h[k]; g_tv.dest[k] = dd[pick][k]; }
            g_tv.destid = di[pick];
            a->hurt = 0;
            pym_travel_soon(now, 1);      // v84 (was pym_travel at once)
            if (g_tv_pend) { g_zap_obj = g_pm[i]; g_zap_n = 0; }      // v86: electricity on the time machine until the warp
            return;
        }
        if (dx * dx + dy * dy > PYM_REACH * PYM_REACH || dz > 3.f || dz < -3.f) {
            static int s_nm; if (dx * dx + dy * dy < 36.f && s_nm < 20) { s_nm++; logs(g_pmk[i] == 1 ? "size objects: hurt near a GROW object but out of reach, " : "size objects: hurt near a SHRINK object but out of reach, "); logn((uint32_t)(__builtin_sqrtf(dx * dx + dy * dy) * 100.f)); logs(" cm flat, "); logn((uint32_t)(int)(dz * 100.f + 100000.f)); logs(" cm up (+100000)\r\n"); flush_log(); }
            continue;
        }
        ZSize* r = size_of(ctx, base, actor, 1);
        if (!r) return;
        float to = g_pmk[i] == 1 ? PYM_GROW : PYM_SHRINK, d = to - r->now;
        r->rate = (d < 0 ? -d : d) * 2.f; if (r->rate < 0.2f) r->rate = 0.2f;      // half a second
        r->target = to;
        a->until = now + PYM_MS; a->again = now + PYM_AGAIN_MS; a->hurt = 0; g_vwuntil = now + 1500u;
        {   // v54: a burst in the object's colour (blue for grow, red for shrink), started on the character like the laser's beam
            uint32_t fa[3] = { g_zmem + (g_pmk[i] == 1 ? 0xC0u : 0xD0u), 0xFFu, 0xFFu };
            uint32_t fx = gcall(ctx, base, sub_00214300, 0, actor, fa, 3);
            if (gptr(fx)) gcall(ctx, base, 0, X86_MEM32(X86_MEM32(fx) + 0xE0u), fx, 0, 0);
            else if (g_pym_log < 24) { g_pym_log++; logs("size objects: the burst effect did not start\r\n"); }
        }
        if (g_pym_log < 24) { g_pym_log++; logs(g_pmk[i] == 1 ? "size objects: actor " : "size objects: actor "); logn(actor); logs(g_pmk[i] == 1 ? " knocked into a GROW object\r\n" : " knocked into a SHRINK object\r\n"); flush_log(); }
        return;
    }
}

// ---- impersonation across body classes (GameCube impersonate.s imp_clip / imp_track / imp_word / imp_play), v30 ----
// mods\characters\impersonate.bin (ImperfectLab): u8 throw-state bitmap[48] (motion state s is bit s & 7 of byte s >> 3), then
// u8 clip maps[3][3][88] ([clip class][player class][clip bone]: the player's bone, 0xff to drop the track).
// A clip of the opponent's set (outside throw states) that isn't in the player's own, sampled for the player's model, is handed
// to the game's samplers as a copy: its tracks on the model's own bones (track word: bone low 16 bits, attachment high 16, 0 =
// own) renumbered onto the player's bones and the dropped ones left out. The samplers (GameCube fn_8019D128 / fn_8019CEA0 /
// fn_8019C75C) are sub_0020DEF0 and sub_0020DD90 (channel: clip +0x1C, per-track key cursors +0x20, model +0x28) and sub_0020D7F0
// (frame: clips +0 and +4, model +0x10); all thiscall, ret 8. A clip: track count +0x2C, tracks +0x30 (16 bytes: word, kind, keys,
// key data). A motion set: groups +0x24 at +0x28 (0x2C each: entries +0x24 at +0x28, 0x18 each: state +0, clip +4).
// Throw states stay the player's own on both sides: sub_0009F910's set argument (0 = the actor's) is turned back to the set it had.
X86_EXTERN_FUNC(__imp__sub_0020DEF0);
X86_EXTERN_FUNC(__imp__sub_0020DD90);
X86_EXTERN_FUNC(__imp__sub_0020D7F0);
static uint8_t g_impbin[48 + 9 * 88];
static const uint32_t I_CLIPHEAD = 0x80u, I_AMAPLEN = 88u;
static void imp_init() {
    char p[700]; path(p, "mods\\characters\\impersonate.bin");
    void* h = CreateFileA(p, 0x80000000u, 1, 0, 3, 0x80, 0);
    if (h == (void*)~(uintptr_t)0) return;
    uint32_t got = 0; ReadFile(h, g_impbin, sizeof(g_impbin), &got, 0); CloseHandle(h);
    if (got == sizeof(g_impbin)) { g_impmaps = g_impbin; logs("impersonation: body-class maps loaded\r\n"); }
}
static int throw_state(uint32_t m) { return g_impmaps && m < 48u * 8u && ((g_impmaps[m >> 3] >> (m & 7)) & 1); }
// the clips of each record's sets: [0] the opponent's outside throw states, [1] the player's own (any state)
struct ClipSet { uint32_t n; uint32_t c[1024]; };
static ClipSet g_cs[2][2];
static void set_clips(uint8_t* base, uint32_t set, int throws_out, ClipSet* out) {
    out->n = 0;
    if (!gptr(set)) return;
    uint32_t ng = X86_MEM32(set + 0x24u);
    for (uint32_t g = 0; g < ng && g < 64u; g++) {
        uint32_t grp = set + 0x28u + g * 0x2Cu, ne = X86_MEM32(grp + 0x24u), ents = X86_MEM32(grp + 0x28u);
        if (!gptr(ents)) continue;
        for (uint32_t e = 0; e < ne && e < 4096u; e++) {
            uint32_t st = X86_MEM32(ents + e * 0x18u), clip = X86_MEM32(ents + e * 0x18u + 4u);
            if (!gptr(clip) || (throws_out && throw_state(st))) continue;
            if (out->n < 1024u) out->c[out->n++] = clip;
        }
    }
}
static int has_clip(const ClipSet* s, uint32_t c) { for (uint32_t i = 0; i < s->n; i++) if (s->c[i] == c) return 1; return 0; }
static void cross_sets(uint8_t* base, ImpRec* r) {
    int k = (int)(r - g_imp);
    set_clips(base, r->oppset, 1, &g_cs[k][0]);
    set_clips(base, r->set, 0, &g_cs[k][1]);
}
// the record impersonating across classes whose actor's model is m
static ImpRec* cross_of(uint8_t* base, uint32_t m) {
    if (!gptr(m)) return 0;
    for (int i = 0; i < 2; i++) {
        ImpRec* r = &g_imp[i];
        if (!r->actor || !(r->on & I_ON_MOVES) || r->map < 0) continue;
        uint32_t inst = X86_MEM32(r->actor + 0x1CCu);
        if (m == inst || (gptr(inst) && m == X86_MEM32(inst))) return r;
    }
    return 0;
}
// remapped copies, made once per clip and map: guest clip (header copy + tracks), and which tracks they keep
struct ClipCopy { uint32_t clip, copy, sum; int map; uint32_t n; uint16_t keep[96]; };
static ClipCopy g_cc[512]; static uint32_t g_ccn = 0;
static int g_cc_logged = 0;
static ClipCopy* clip_copy(X86Context& ctx, uint8_t* base, ImpRec* r, uint32_t clip) {
    int k = (int)(r - g_imp);
    if (!gptr(clip) || !has_clip(&g_cs[k][0], clip) || has_clip(&g_cs[k][1], clip)) return 0;
    uint32_t nt = X86_MEM32(clip + 0x2Cu), tr = X86_MEM32(clip + 0x30u);
    if (!gptr(tr) || nt > 4096u) return 0;
    // a clip's address can be reused once its motion set is freed: a copy is known by its track words too
    uint32_t sum = nt * 2654435761u ^ tr;
    for (uint32_t t = 0; t < nt; t++) sum = (sum ^ X86_MEM32(tr + t * 16u)) * 16777619u;
    ClipCopy* slot = 0;
    for (uint32_t i = 0; i < g_ccn; i++) if (g_cc[i].clip == clip && g_cc[i].map == r->map) { if (g_cc[i].sum == sum) return &g_cc[i]; slot = &g_cc[i]; }
    if (!slot && g_ccn >= 512u) return 0;
    const uint8_t* map = g_impmaps + 48 + r->map * (int)I_AMAPLEN;
    ClipCopy c; c.clip = clip; c.map = r->map; c.n = 0; c.sum = sum;
    uint32_t words[96];
    for (uint32_t t = 0; t < nt && c.n < 96u; t++) {
        uint32_t w = X86_MEM32(tr + t * 16u);
        if ((w >> 16) == 0) { uint32_t b = w & 0xFFFFu; if (b >= I_AMAPLEN || map[b] == 0xFF) continue; w = map[b]; }
        c.keep[c.n] = (uint16_t)t; words[c.n] = w; c.n++;
    }
    uint32_t g = guest_malloc(ctx, base, I_CLIPHEAD + c.n * 16u + 16u);
    if (!g) return 0;
    g = (g + 15u) & ~15u;
    for (uint32_t o = 0; o < I_CLIPHEAD; o += 4) X86_MEM32(g + o) = X86_MEM32(clip + o);
    uint32_t nt2 = g + I_CLIPHEAD;
    for (uint32_t i = 0; i < c.n; i++) {
        uint32_t src = tr + (uint32_t)c.keep[i] * 16u, dst = nt2 + i * 16u;
        X86_MEM32(dst) = words[i]; X86_MEM32(dst + 4u) = X86_MEM32(src + 4u); X86_MEM32(dst + 8u) = X86_MEM32(src + 8u); X86_MEM32(dst + 12u) = X86_MEM32(src + 12u);
    }
    X86_MEM32(g + 0x2Cu) = c.n; X86_MEM32(g + 0x30u) = nt2;
    c.copy = g;
    if (g_cc_logged++ < 6) { logs("impersonation: clip "); logn(clip); logs(" renumbered, "); logn(c.n); logs(" of "); logn(nt); logs(" tracks kept\r\n"); flush_log(); }
    if (slot) { *slot = c; return slot; }
    g_cc[g_ccn] = c;
    return &g_cc[g_ccn++];
}
static uint32_t g_cursor = 0;   // guest scratch: per-track key cursors of a copy (96 words)
// a channel sampler (clip +0x1C, cursors +0x20, model +0x28) with the copy in place of the clip, its cursors gathered and put back
static void sample_channel(X86Context& ctx, uint8_t* base, X86Func* orig) {
    uint32_t ch = ctx.ecx, clip = gptr(ch) ? X86_MEM32(ch + 0x1Cu) : 0;
    ImpRec* r = g_impmaps && clip ? cross_of(base, X86_MEM32(ch + 0x28u)) : 0;
    ClipCopy* c = r ? clip_copy(ctx, base, r, clip) : 0;
    uint32_t cur = c ? X86_MEM32(ch + 0x20u) : 0;
    if (c && !g_cursor) { g_cursor = guest_malloc(ctx, base, 96u * 4u + 16u); if (g_cursor) g_cursor = (g_cursor + 15u) & ~15u; }
    if (!c || !gptr(cur) || !g_cursor) { orig(ctx, base); return; }
    for (uint32_t i = 0; i < c->n; i++) X86_MEM32(g_cursor + i * 4u) = X86_MEM32(cur + (uint32_t)c->keep[i] * 4u);
    X86_MEM32(ch + 0x1Cu) = c->copy; X86_MEM32(ch + 0x20u) = g_cursor;
    orig(ctx, base);
    X86_MEM32(ch + 0x1Cu) = clip; X86_MEM32(ch + 0x20u) = cur;
    for (uint32_t i = 0; i < c->n; i++) X86_MEM32(cur + (uint32_t)c->keep[i] * 4u) = X86_MEM32(g_cursor + i * 4u);
}
X86_FUNC(sub_0020DEF0) { g_gb = base; sample_channel(ctx, base, __imp__sub_0020DEF0); }
X86_FUNC(sub_0020DD90) { g_gb = base; sample_channel(ctx, base, __imp__sub_0020DD90); }
X86_FUNC(sub_0020D7F0) { g_gb = base;
    uint32_t fr = ctx.ecx;
    ImpRec* r = g_impmaps && gptr(fr) ? cross_of(base, X86_MEM32(fr + 0x10u)) : 0;
    if (!r) { __imp__sub_0020D7F0(ctx, base); return; }
    uint32_t c0 = X86_MEM32(fr), c1 = X86_MEM32(fr + 4u);
    ClipCopy* a = c0 ? clip_copy(ctx, base, r, c0) : 0;
    ClipCopy* b = c1 ? clip_copy(ctx, base, r, c1) : 0;
    if (a) X86_MEM32(fr) = a->copy;
    if (b) X86_MEM32(fr + 4u) = b->copy;
    __imp__sub_0020D7F0(ctx, base);
    if (a) X86_MEM32(fr) = c0;
    if (b) X86_MEM32(fr + 4u) = c1;
}
// GameCube imp_play: a throw state an actor impersonating across classes plays from its own set comes from the set it had, and
// so does one it hands its opponent (a throw's victim side) from the opponent's set it took.
static uint32_t imp_play_set(uint8_t* base, uint32_t actor, uint32_t motion, uint32_t set) {
    if (!throw_state(motion)) return set;
    for (int i = 0; i < 2; i++) {
        ImpRec* r = &g_imp[i];
        if (!r->actor || !(r->on & I_ON_MOVES) || r->map < 0) continue;
        if (!set && r->actor == actor) return r->set;
        if (set && set == r->oppset && r->opp == actor) return r->set;
    }
    return set;
}

// ---- world batch culling for big levels, v31 ----
// Every visible sector draws all its batches each frame (sub_001CE690: a precompiled push buffer of the batch's indices, parsed on the
// CPU by the port), so a city-sized .nil is slow. For levels made by our tools (sector 0's first bounding plane at |d| >= 60000) a world
// batch (sector +0x18 array of 0x80-byte batches, count u16 +0x14; bounds min +0x20, max +0x30) is skipped when its box lies wholly
// behind the camera or farther than CULL_FAR. Camera view: [[0x4B4080] + 0x3A0], position +0x30, forward +0x10 (portal test sub_000AA820).
X86_EXTERN_FUNC(__imp__sub_001CE690);
static const float CULL_FAR = 500.f;   // v34: 600 m (450 popped in visibly once culling was actually on)
struct CullRange { uint32_t lo, hi; };
static CullRange g_cr[256];
static uint32_t g_crworld, g_crn, g_crsecs, g_cron;
static uint32_t g_ph_clock = 0; static bool g_ph = false;
static bool pym_here(uint8_t* base, uint32_t now) {
    if (now == g_ph_clock && now) return g_ph;
    g_ph_clock = now; g_ph = false; float q[3];
    if (!g_tagseen || g_tagseen != g_crworld) return false;      // the world being drawn has no place-tagged batches = not the PymTech Lab
    for (uint32_t i = 0; i < 32u && !g_ph; i++) if (g_pm[i] && g_pmk[i] == 4 && pym_pos(base, g_pm[i], q)) g_ph = true;
    return g_ph;
}
static uint32_t g_view;   // v37: the camera view, captured from the portal walk's argument (0x4B4080 is 0 at draw time on the port)
// v56: the camera goes with a tunnel move: every position within 60 m of the place left, in the camera view (0x400 bytes) and in
// what its first 0x100 bytes point at, is shifted by the same step (called for 1.5 s: a value written back gets shifted again)
// v59: v56-v58 shifted the view only; the log showed one value coming back every frame: the view is rewritten from the camera's own
// state, which glided over (the "slow" move). So when a move starts, the game's memory (0x10000 .. 64 MB, committed pages only) is
// searched for every copy of the view's position (within 2 cm on each axis): those are the camera's own. Around each one (0x200
// bytes either side) every position near the place left is shifted, as in the view. Repeated for 1.5 s for values written back.
static uint32_t g_cam[32], g_camn = 0;
// v60: the last four different views the game walked its world with (the last one alone can be a shadow or light view, as in v59's
// test: 32 junk matches); a move picks the one that stands near the place left and looks along a unit vector
// (g_views, g_camview: declared before pym_snap)
static uint32_t pym_viewnow() { return g_camview ? g_camview : (g_view ? g_view : g_views[0]); }
static void view_note(uint32_t v) {
    for (int i = 0; i < 4; i++) if (g_views[i] == v) return;
    for (int i = 3; i > 0; i--) g_views[i] = g_views[i - 1];
    g_views[0] = v;
}
static void pym_cam_find(uint8_t* base, const float* cp) {
    g_camn = 0;
    uint64_t a = 0x10000ull;
    while (a < 0x04000000ull && g_camn < 32u) {
        MemInfo mi;
        if (!VirtualQuery(g_gb + a, &mi, sizeof mi) || !mi.size) break;
        uint64_t lo = (uint64_t)((uint8_t*)mi.base - g_gb), hi = lo + mi.size;
        if (hi > 0x04000000ull) hi = 0x04000000ull;
        if (mi.state == 0x1000u && !(mi.prot & 0x101u) && mi.prot) {
            uint32_t p = (uint32_t)((a + 3ull) & ~3ull), e = (uint32_t)hi;
            for (; p + 12u <= e && g_camn < 32u; p += 4u) {
                float dx = X86_MEMF32(p) - cp[0];
                if (!(dx <= 0.02f && dx >= -0.02f)) continue;      // v61: written so that NaN fails (v59 / v60 counted every NaN in memory as a match)
                float dy = X86_MEMF32(p + 4u) - cp[1], dz = X86_MEMF32(p + 8u) - cp[2];
                if (!(dy <= 0.02f && dy >= -0.02f && dz <= 0.02f && dz >= -0.02f)) continue;
                g_cam[g_camn++] = p;
            }
        }
        if (hi <= a) break;
        a = hi;
    }
}
static void pym_camsearch(uint8_t* base) {
    bool ok = g_tsn > 0;
    for (uint32_t i = 0; i < g_tsn; i++) ok = ok && pym_is_tsc(base, g_tsc[i]);
    if (ok) return;
    g_tsn = 0;
    uint32_t act[4]; int na = 0; for (int k = 0; k < 4; k++) if (gptr(g_pa[k].actor)) act[na++] = g_pa[k].actor;
    if (!na) return;
    uint64_t a = 0x10000ull;
    while (a < 0x04000000ull && g_tsn < 8u) {
        MemInfo mi;
        if (!VirtualQuery(g_gb + a, &mi, sizeof mi) || !mi.size) break;
        uint64_t lo = (uint64_t)((uint8_t*)mi.base - g_gb), hi = lo + mi.size;
        if (hi > 0x04000000ull) hi = 0x04000000ull;
        if (mi.state == 0x1000u && !(mi.prot & 0x101u) && mi.prot) {
            for (uint32_t p = (uint32_t)((a + 3ull) & ~3ull), e = (uint32_t)hi; p + 4u <= e && g_tsn < 8u; p += 4u) {
                uint32_t w = X86_MEM32(p); bool f = false;
                for (int k = 0; k < 4; k++) f = f || (w && w == g_views[k]);
                if (!f || p < 928u + 0x10000u) continue;
                { static int s_hl = 0; if (s_hl < 24) { s_hl++; logs("camera: the view "); logx(w); logs(" is held at "); logx(p); logs(" ("); logx(p & 15u); logs(" mod 16)\r\n"); } }
                uint32_t c = p - 928u;
                if (!pym_is_tsc(base, c)) continue;
                bool dup = false; for (uint32_t i = 0; i < g_tsn; i++) dup = dup || g_tsc[i] == c;
                if (dup) continue;
                g_tsc[g_tsn++] = c;
                if (g_tsc_log < 20) { g_tsc_log++; logs("camera: tSimCamera at "); logx(c); logs(" +0x1F4 = "); logx(X86_MEM32(c + 0x1F4u)); logs(" +0x1FC = "); logx(X86_MEM32(c + 0x1FCu)); logs(" +4 = "); logx(X86_MEM32(c + 4u)); logs(", its view +928 = "); logx(X86_MEM32(c + 928u)); logs(", +0x30 = "); logn((uint32_t)(int)(X86_MEMF32(c + 0x30u) + 1000.f)); logs(","); logn((uint32_t)(int)(X86_MEMF32(c + 0x34u) + 1000.f)); logs(","); logn((uint32_t)(int)(X86_MEMF32(c + 0x38u) + 1000.f)); logs(" (+1000), portal view "); logx(g_view); logs("\r\n"); flush_log(); }
            }
        }
        if (hi <= a) break;
        a = hi;
    }
    if (!g_tsn && g_tsc_log < 20) { g_tsc_log++; logs("camera: no tSimCamera found (nothing holds a portal view at +928 with 1.0 at +1324 or +1340)\r\n"); flush_log(); }
}
// v62: v61 found the view's two copies (0x00764D80, 0x00764F80) but 8 values a frame still came back: the camera's real, smoothed
// position is somewhere else and GLIDES to the fighters. A gliding value is easy to tell: it is the only thing in memory that lies
// BETWEEN the two places (the lab is 18.8 m up, the Quantum Realm 131 m down, nothing is in between) and moves. So for the first
// frames after a move all memory is searched for positions in that gap (30 m clear of both ends, within 60 m flat of the way,
// no exact zeros); one seen again a frame later, further along, is a glider and is put where it was heading
// (value + what is left of the step, judged from its height).
// v64: v63's search of all memory caught the camera on the first trip: gliders at 0x00765164, 0x00765184, 0x00765194 (and later
// 0x007651A4, 0x0076503C) = the view (0x00764F50) + 0x214, 0x234, 0x244, 0x254, 0xEC: the camera's smoothed positions live right
// behind its view. On later trips some other moving thing was caught first and the search stopped before the camera reached the
// gap. So no more searching all memory (and no pause): for 3 s after a move, every frame, any position in the gap inside the
// camera's own block (view - 0x400 .. view + 0x800) is put where it is heading. Nothing still lives in that block's gap.
static uint32_t g_glclock = 0;
static void pym_cam_glide(uint8_t* base, const float* from, const float* to, uint32_t now) {
    uint32_t v = g_camview;
    if (!gptr(v) || now == g_glclock) return;
    g_glclock = now;
    float d[3] = { to[0] - from[0], to[1] - from[1], to[2] - from[2] };
    float zlo = (from[2] < to[2] ? from[2] : to[2]) + 30.f, zhi = (from[2] < to[2] ? to[2] : from[2]) - 30.f;
    if (to[2] < from[2] && to[2] < 0.f) zlo += 15.f;      // v65: a camera at rest high over a deep place's wide floor is no glider
    if (!(zhi > zlo)) return;
    uint32_t lo = v - 0x400u, n = 0;
    if (!gptr(lo) || !gptr(lo + 0xC00u)) return;
    for (uint32_t p = lo; p + 12u <= lo + 0xC00u; p += 4u) {
        float z = X86_MEMF32(p + 8u);
        if (!(z > zlo && z < zhi)) continue;
        float x = X86_MEMF32(p), y = X86_MEMF32(p + 4u);
        float t = (z - from[2]) / d[2], ex = x - (from[0] + d[0] * t), ey = y - (from[1] + d[1] * t);
        if (!(ex < 60.f && ex > -60.f && ey < 60.f && ey > -60.f) || x == 0.f || y == 0.f) continue;
        float u = (z - (from[2] + 3.f)) / d[2]; if (u < 0.f) u = 0.f; if (u > 1.f) u = 1.f;
        for (uint32_t k = 0; k < 3u; k++) X86_MEMF32(p + 4u * k) += d[k] * (1.f - u);
        n++; p += 8u;
        if (g_gl_log < 60) { g_gl_log++; logs("tunnel: glider at view+"); logx(p - 8u - v); logs(to[2] > from[2] ? " put ahead (way back)\r\n" : " put ahead (way out)\r\n"); }
    }
    if (n) flush_log();
}
// v65: how far up or down of the place left a camera value may be: up to 60 m, but never nearer than 4.5 m to zero height (the lab,
// 18.8 m up: 14.3 m as before; the Quantum Realm, 131 m down: 60 m. v64 used 14 m for both, and the wide arena's camera stands
// higher than that over its floor: on the way BACK nothing was found, nothing shifted, and the camera slid home)
static float pym_tolz(const float* from) { float a = from[2] < 0.f ? -from[2] : from[2]; a -= 4.5f; return a > 60.f ? 60.f : a; }
static float g_vwlast[3]; static uint32_t g_vwclock = 0; static int g_vw_log = 0;
static void pym_view_watch(uint8_t* base, uint32_t now) {      // v65: after a size change, note any jump of the view (the "camera cuts")
    uint32_t v = g_camview ? g_camview : g_views[0];
    if (!gptr(v) || now == g_vwclock) return;
    float p[3] = { X86_MEMF32(v + 0x30u), X86_MEMF32(v + 0x34u), X86_MEMF32(v + 0x38u) };
    if (g_vwclock && now - g_vwclock < 200u) {
        float x = p[0] - g_vwlast[0], y = p[1] - g_vwlast[1], z = p[2] - g_vwlast[2], l = x * x + y * y + z * z;
        if (l > 2.25f && g_vw_log < 30) { g_vw_log++; logs("size objects: the view jumped "); logn((uint32_t)(__builtin_sqrtf(l) * 10.f)); logs(" dm in one frame, to "); logn((uint32_t)(int)(p[0] + 1000.f)); logs(","); logn((uint32_t)(int)(p[1] + 1000.f)); logs(","); logn((uint32_t)(int)(p[2] + 1000.f)); logs(" (+1000)\r\n"); flush_log(); }
    }
    g_vwlast[0] = p[0]; g_vwlast[1] = p[1]; g_vwlast[2] = p[2]; g_vwclock = now;
}
static void pym_camera(uint8_t* base, const float* from, const float* to, int first) {
    return;      // v80: OFF. The camera object is known now (tSimCamera, found by its view at +928); the blind shifting of memory round
    // camera copies (v56-v79) never stopped the slide and is the likely cause of the two crashes in camera code (pointers turned into floats)
    float d[3] = { to[0] - from[0], to[1] - from[1], to[2] - from[2] }; const float tz = pym_tolz(from);
    if ((from[2] < 14.5f && from[2] > -14.5f) || d[2] * d[2] < 900.f) return;      // a place this near zero height can't be told from empty fields: leave the camera alone
    if (first) {
        g_camview = 0; g_camn = 0;
        float cp[3] = { 0, 0, 0 };
        for (int i = 0; i < 4 && !g_camview; i++) {
            uint32_t c = g_views[i]; if (!gptr(c)) continue;
            float x = X86_MEMF32(c + 0x30u) - from[0], y = X86_MEMF32(c + 0x34u) - from[1], z = X86_MEMF32(c + 0x38u) - from[2];
            float fx = X86_MEMF32(c + 0x10u), fy = X86_MEMF32(c + 0x14u), fz = X86_MEMF32(c + 0x18u), fl = fx * fx + fy * fy + fz * fz;
            if (g_cam_log < 40) { logs("tunnel: view "); logx(c); logs(" at "); logn((uint32_t)(int)(x + from[0] + 1000.f)); logs(","); logn((uint32_t)(int)(y + from[1] + 1000.f)); logs(","); logn((uint32_t)(int)(z + from[2] + 1000.f)); logs(" (+1000)\r\n"); }
            if (!(x == x && y == y && z == z) || x > 60.f || x < -60.f || y > 60.f || y < -60.f || z > tz || z < -tz || !(fl > 0.25f && fl < 4.f)) continue;      // v75: forward 0.5 .. 2 long (v74 and before 0.9 .. 1.1: some trips found 'no view near the place left' with the camera right there)
            g_camview = c; cp[0] = x + from[0]; cp[1] = y + from[1]; cp[2] = z + from[2];
        }
        if (!g_camview) {      // v74: v65 then used the last view anyway; v73's crash (a pointer turned into the float 171.58 in the drawing code)
            // came right after such a trip: that "view" was not the camera, and shifting it and what it points at broke the game
            if (g_cam_log < 40) { logs("tunnel: no view near the place left: the camera is left alone\r\n"); }
        } else
        if (g_camview) pym_cam_find(base, cp);
        if (g_camn >= 32u) g_camn = 0;      // that many copies is not a camera: junk
        if (g_cam_log < 40) { g_cam_log++; logs("tunnel: camera position kept in "); logn(g_camn); logs(" places:"); for (uint32_t i = 0; i < g_camn && i < 12u; i++) { logs(" "); logx(g_cam[i]); } logs(" (view "); logx(g_camview); logs(")\r\n"); flush_log(); }
    }
    if (!first) pym_cam_glide(base, from, to, X86_MEM32(CLOCK));
    uint32_t v = g_camview; if (!gptr(v)) return;
    uint32_t n = pym_shift(base, v, 0x400u, from, 60.f, d, tz);
    for (uint32_t i = 0; i < g_camn; i++) {
        uint32_t lo = g_cam[i] > 0x10200u ? g_cam[i] - 0x200u : 0x10000u;
        bool mine = false; for (int k = 0; k < 4; k++) mine = mine || (gptr(g_pa[k].actor) && g_cam[i] >= g_pa[k].actor && g_cam[i] < g_pa[k].actor + 0x600u);
        if (!mine) n += pym_shift(base, lo, g_cam[i] + 0x200u - lo, from, 60.f, d, tz);      // v75: 0x200 either side again. v72 cut it to the copy alone thinking it caused the deaths; v73 showed the deaths were the FALL heights, and since v72 the camera glides again (v70/v71: "the proper speed")
    }
    for (uint32_t o = 0; o < 0x100u; o += 4u) {
        uint32_t q = X86_MEM32(v + o);
        if (!gptr(q) || (q >= v && q < v + 0x400u)) continue;
        bool actor = false; for (int i = 0; i < 4; i++) actor = actor || q == g_pa[i].actor;
        if (!actor) n += pym_shift(base, q, 0x400u, from, 60.f, d, tz);
    }
    if (first ? g_cam_log < 60 : (n && g_gl_log < 40)) { if (first) g_cam_log++; else g_gl_log++; logs(first ? "tunnel: camera at the move, " : "tunnel: camera afterwards, "); logn(n); logs(to[2] > from[2] ? " position values shifted (way back)\r\n" : " position values shifted (way out)\r\n"); flush_log(); }
}
static void cull_scan(uint8_t* base) {
    static int s_hit; if (!s_hit) { s_hit = 1; logs("cull: hook reached\r\n"); flush_log(); }
    uint32_t w = X86_MEM32(0x4C33F0u);
    uint32_t n = gptr(w) ? X86_MEM32(w + 0x0Cu) : 0u, secs = n ? X86_MEM32(w + 0x12Cu) : 0u;
    if (w == g_crworld && n == g_crn && secs == g_crsecs) return;
    g_crworld = w; g_crn = n; g_crsecs = secs; g_cron = 0;
    static int s_diag;   // v35: say why culling is or isn't on, for the first few world changes
    if (s_diag < 6 && w) {
        s_diag++; logs("cull: world "); logx(w); logs(gptr(w) ? " ok" : " REJECTED"); logs(" sectors "); logn(n); logs(" array "); logx(secs);
        if (gptr(secs) && n) { uint32_t pl = X86_MEM32(secs + 0x20u); logs(" portals "); logn(X86_MEM8(secs + 0x17u)); logs(" plane "); logx(pl);
            if (gptr(pl)) { float d = X86_MEMF32(pl + 0x0Cu); logs(" |d| "); logn((uint32_t)(d < 0.f ? -d : d)); } }
        logs("\r\n"); flush_log();
    }
    uint32_t k = 0;
    if (gptr(secs) && n) {
        uint8_t np = X86_MEM8(secs + 0x17u); uint32_t pl = X86_MEM32(secs + 0x20u);
        if (np && gptr(pl)) { float d = X86_MEMF32(pl + 0x0Cu); if (d <= -60000.f || d >= 60000.f) g_cron = 1; }
        for (uint32_t i = 0; i < n && k < 256u; i++) {
            uint32_t s = secs + i * 0x1B0u, a = X86_MEM32(s + 0x18u); uint32_t c = X86_MEM16(s + 0x14u);
            if (gptr(a) && c) { g_cr[k].lo = a; g_cr[k].hi = a + c * 0x80u; k++; }
        }
    }
    g_crn = n; if (!g_cron) k = 0;
    for (uint32_t i = k; i < 256u; i++) g_cr[i].lo = g_cr[i].hi = 0;
    if (g_cron) { logs("cull: big level, sectors "); logn(n); logs("\r\n"); }
}
// ---- v189: WALL CUT-AWAY (2026-11-25, the Church's outside walls; Alex: "we're gonna want the engine change for the walls visible
// from one side"). A stage's .nsa can carry the line (a comment to the game):
//   ;turlin wallcut <outer box x0 y0 z0 x1 y1 z1> <inner box x0 y0 z0 x1 y1 z1> <reach>          (game metres)
// Every level batch whose box lies inside the outer box and does not reach into the inner box (= the shell of a building: the
// outside of its walls, built in sections, each section its own batches) is left out of a view while the line from that view's
// camera to a fighter passes within <reach> of its box - and only while the camera is outside the inner box (from inside, outside
// faces point away anyway). So the building has an outside, and the camera still sees the fight through the wall it stands behind.
// The fighters are the last four actors of kind 0 / 7 seen by pym_tick that stand inside the outer box; the line ends 1 m above a
// fighter's feet.
struct WallCut { float o[6], in[6], reach; };
static WallCut g_wc[4]; static int g_wcn = 0;
static uint32_t g_wca[4], g_wcs[4];
static void wc_note(uint32_t actor, uint32_t now) {
    int k = -1, old = 0; uint32_t oa = 0;
    for (int i = 0; i < 4; i++) { if (g_wca[i] == actor) { k = i; break; } uint32_t age = g_wca[i] ? now - g_wcs[i] : 0xFFFFFFFFu; if (age >= oa) { oa = age; old = i; } }
    if (k < 0) { k = old; g_wca[k] = actor; }
    g_wcs[k] = now;
}
static bool wc_num(const uint8_t* t, uint32_t& q, uint32_t e, float& out) {
    while (q < e && (t[q] == ' ' || t[q] == '\t')) q++;
    if (q >= e) return false;
    bool neg = false; if (t[q] == '-') { neg = true; q++; } else if (t[q] == '+') q++;
    float r = 0.f, sc = 1.f; bool dot = false, any = false;
    while (q < e) { char c = (char)t[q]; if (c == '.' && !dot) dot = true; else if (c >= '0' && c <= '9') { any = true; if (dot) { sc *= 0.1f; r += (float)(c - '0') * sc; } else r = r * 10.f + (float)(c - '0'); } else break; q++; }
    out = neg ? -r : r; return any;
}
__attribute__((noinline)) static void wc_init(const uint8_t* txt, uint32_t len) {
    g_wcn = 0; static const char KEY[] = ";turlin wallcut ";
    for (uint32_t i = 0; i < len; ) {
        uint32_t e = i; while (e < len && txt[e] != '\n' && txt[e] != '\r') e++;
        uint32_t k = 0; while (KEY[k] && i + k < e && up((char)txt[i + k]) == up(KEY[k])) k++;
        if (!KEY[k] && g_wcn < 4) {
            float v[13]; int n = 0; uint32_t q = i + k; while (n < 13 && wc_num(txt, q, e, v[n])) n++;
            bool ok = n == 13 && v[12] > 0.f && v[12] < 60.f;
            for (int a = 0; a < 3 && ok; a++) ok = v[a] < v[a + 3] && v[6 + a] < v[9 + a];
            if (ok) {
                WallCut& W = g_wc[g_wcn++]; for (int a = 0; a < 6; a++) { W.o[a] = v[a]; W.in[a] = v[6 + a]; } W.reach = v[12];
                logs("wall cut: level pieces between the boxes ("); for (int a = 0; a < 6; a++) { gl_logf(W.in[a]); logs(a < 5 ? " " : ") and ("); } for (int a = 0; a < 6; a++) { gl_logf(W.o[a]); logs(a < 5 ? " " : ")"); }
                logs(" are left out within "); gl_logf(W.reach); logs(" m of the line from the camera to a fighter\r\n");
            } else { logs("wall cut: a \";turlin wallcut\" line was not understood ("); logn((uint32_t)n); logs(" numbers; 13 wanted)\r\n"); }
        }
        i = e; while (i < len && (txt[i] == '\n' || txt[i] == '\r')) i++;
    }
}
static uint32_t g_wc_world = 0, g_wc_cand = 0, g_wc_cut = 0;
static bool wc_hide(uint8_t* base, uint32_t b, uint32_t view) {
    V3 mn = gv3(base, b + 0x20u), mx = gv3(base, b + 0x30u);
    for (int r = 0; r < g_wcn; r++) {
        const WallCut& W = g_wc[r];
        if (!(mn.x >= W.o[0] && mn.y >= W.o[1] && mn.z >= W.o[2] && mx.x <= W.o[3] && mx.y <= W.o[4] && mx.z <= W.o[5])) continue;
        if (mn.x < W.in[3] && mx.x > W.in[0] && mn.y < W.in[4] && mx.y > W.in[1] && mn.z < W.in[5] && mx.z > W.in[2]) continue;      // reaches into the room: not a shell piece
        g_wc_cand++;
        if (!gptr(view)) return false;
        float p[3] = { X86_MEMF32(view + 0x30u), X86_MEMF32(view + 0x34u), X86_MEMF32(view + 0x38u) };
        if (!(p[0] == p[0] && p[1] == p[1] && p[2] == p[2])) return false;
        if (p[0] > W.in[0] && p[0] < W.in[3] && p[1] > W.in[1] && p[1] < W.in[4] && p[2] > W.in[2] && p[2] < W.in[5]) return false;      // camera in the room
        float lo[3] = { mn.x - W.reach, mn.y - W.reach, mn.z - W.reach }, hi[3] = { mx.x + W.reach, mx.y + W.reach, mx.z + W.reach };
        for (int k = 0; k < 4; k++) {
            // a noted fighter counts for as long as it still is a fighter standing at this building (no time limit: the end-of-match
            // cameras must see through the walls too, whether or not the fighters are still being updated)
            uint32_t a = g_wca[k]; if (!gptr(a)) continue;
            uint8_t kd = X86_MEM8(a + 0x10u); if (kd != 0 && kd != 7) continue;
            float f[3] = { X86_MEMF32(a + 0x90u + 48u), X86_MEMF32(a + 0x90u + 52u), X86_MEMF32(a + 0x90u + 56u) + 1.0f };
            if (!(f[0] == f[0] && f[1] == f[1] && f[2] == f[2])) continue;
            if (!(f[0] > W.o[0] && f[0] < W.o[3] && f[1] > W.o[1] && f[1] < W.o[4] && f[2] > W.o[2] - 5.f && f[2] < W.o[5] + 5.f)) continue;
            float t0 = 0.f, t1 = 1.f; bool hit = true;      // the line camera -> fighter against the box grown by the reach (slabs)
            for (int ax = 0; ax < 3 && hit; ax++) {
                float d = f[ax] - p[ax];
                if (d > -1e-6f && d < 1e-6f) hit = p[ax] >= lo[ax] && p[ax] <= hi[ax];
                else { float u = (lo[ax] - p[ax]) / d, w = (hi[ax] - p[ax]) / d; if (u > w) { float c = u; u = w; w = c; } if (u > t0) t0 = u; if (w < t1) t1 = w; hit = t0 <= t1; }
            }
            if (hit) return true;
        }
        return false;
    }
    return false;
}
X86_FUNC(sub_001CE690) { g_gb = base;
    uint32_t b = X86_MEM32(ctx.esp + 4u);
    cull_scan(base);
    if (g_cron) {
        bool world = false;
        for (uint32_t i = 0; i < 256u && g_cr[i].hi; i++) if (b >= g_cr[i].lo && b < g_cr[i].hi && !((b - g_cr[i].lo) & 0x7Fu)) { world = true; break; }
        static int s_bl;   // v36: why batches do or don't match the world ranges
        if (s_bl < 3) { s_bl++; logs("cull: batch "); logx(b); logs(world ? " world" : " not world"); logs(" range0 "); logx(g_cr[0].lo); logs("-"); logx(g_cr[0].hi); logs("\r\n"); flush_log(); }
        uint32_t cam = 0, view = world ? g_view : 0u;
        static int s_vl; if (world && s_vl < 2) { s_vl++; logs("cull: cam "); logx(cam); logs(" view "); logx(view); logs(gptr(view) ? " ok\r\n" : " REJECTED\r\n"); flush_log(); }
        static uint32_t s_farlog;
        if (gptr(view) && s_farlog != g_crworld) {   // v33: the camera's far distance, to size the sky dome
            s_farlog = g_crworld; float fv = X86_MEMF32(view + 0x28Cu), nv = X86_MEMF32(view + 0x288u);
            logs("cull: view far "); logn((uint32_t)(fv > 0.f && fv < 4e9f ? fv : 0.f)); logs(" near*100 "); logn((uint32_t)(nv > 0.f && nv < 4e7f ? nv * 100.f : 0.f)); logs("\r\n"); flush_log();
        }
        // v70: PLACES. A batch whose box has min z <= -40000 belongs to tunnel place n = -(min z) - 50000 (mkigb TAGS: Pym Lab's
        // Quantum Realm 1, 2099 2). It is drawn only while everyone is at that place, and then without the distance cull (2099's
        // far city); every untagged batch (the lab) is drawn only while nobody is away. So the places can overlap in space.
        if (world && gptr(b)) {
            if (g_wcn) {      // v189: the wall cut-away
                if (g_wc_world != g_crworld) { g_wc_world = g_crworld; g_wc_cand = 0; g_wc_cut = 0; }
                // the camera = the view being drawn, [0x53BCE0] (set by sub_002086E0 from the frame draw 0x299F0: [camera + 0x3A0]; the camera's
                // matrix is copied into its first 0x40 bytes, position at +0x30). The portal walk's view (g_view) is never set on a
                // one-sector level like the Church (no "cull: view far" line in its log), so it is only the fallback.
                uint32_t wv = X86_MEM32(0x53BCE0u); if (!gptr(wv)) wv = view;
                uint32_t c0 = g_wc_cand; bool hide = wc_hide(base, b, wv);
                if (g_wc_cand != c0 && c0 == 0) { logs("wall cut: this level has shell pieces (the first one's box starts at "); gl_logf(X86_MEMF32(b + 0x20u)); logs(" "); gl_logf(X86_MEMF32(b + 0x24u)); logs(" "); gl_logf(X86_MEMF32(b + 0x28u)); logs("); view "); logx(wv); if (gptr(wv)) { logs(" camera at "); gl_logf(X86_MEMF32(wv + 0x30u)); logs(" "); gl_logf(X86_MEMF32(wv + 0x34u)); logs(" "); gl_logf(X86_MEMF32(wv + 0x38u)); } else logs(" NO CAMERA: nothing can be cut"); logs("; fighters noted "); { uint32_t nf = 0; for (int q = 0; q < 4; q++) nf += gptr(g_wca[q]) ? 1u : 0u; logn(nf); } logs("\r\n"); flush_log(); }
                if (hide) {
                    if (g_wc_cut < 3) { logs("wall cut: a piece left out (box "); gl_logf(X86_MEMF32(b + 0x20u)); logs(" "); gl_logf(X86_MEMF32(b + 0x24u)); logs(" .. "); gl_logf(X86_MEMF32(b + 0x30u)); logs(" "); gl_logf(X86_MEMF32(b + 0x34u)); logs("), camera at "); gl_logf(X86_MEMF32(wv + 0x30u)); logs(" "); gl_logf(X86_MEMF32(wv + 0x34u)); logs(" "); gl_logf(X86_MEMF32(wv + 0x38u)); logs("\r\n"); flush_log(); }
                    g_wc_cut++; ctx.eax = 0; ctx.esp += 4u; return;
                }
            }
            float tz = X86_MEMF32(b + 0x28u);
            if (tz <= -40000.f) {
                uint32_t tg = (uint32_t)(-tz - 50000.f + 0.5f);
                g_tagseen = g_crworld;
                int cp = pym_campl(base, view);
                bool here = cp >= 0 ? (uint32_t)cp == tg : (g_tv.away && (g_tv.destid == tg || !g_tv.destid));
                if (!here) { g_pf_vskip++; ctx.eax = 0; ctx.esp += 4u; return; }
                g_pf_draw++;
                unsigned long long q0 = __builtin_ia32_rdtsc(); __imp__sub_001CE690(ctx, base); g_pf_bt += __builtin_ia32_rdtsc() - q0;
                return;
            }
            if (g_tagseen == g_crworld) { int cp = pym_campl(base, view); if (cp >= 0 ? cp != 0 : (g_tv.away && g_tv.destid)) { g_pf_vskip++; ctx.eax = 0; ctx.esp += 4u; return; } }
        }
        if (gptr(view)) {
            V3 p = gv3(base, view + 0x30u), f = gv3(base, view + 0x10u), mn = gv3(base, b + 0x20u), mx = gv3(base, b + 0x30u);
            float fl = vdot(f, f);
            // nearest point of the box to the camera
            V3 q = v3(p.x < mn.x ? mn.x : p.x > mx.x ? mx.x : p.x, p.y < mn.y ? mn.y : p.y > mx.y ? mx.y : p.y, p.z < mn.z ? mn.z : p.z > mx.z ? mx.z : p.z);
            V3 dq = vsub(q, p);
            bool cull = vdot(dq, dq) > CULL_FAR * CULL_FAR;
            if (!cull && fl > 0.25f && fl < 4.f) {   // wholly behind: every corner's distance along forward below -5
                float best = -1e30f;
                for (int c = 0; c < 8; c++) {
                    V3 k = v3(c & 1 ? mx.x : mn.x, c & 2 ? mx.y : mn.y, c & 4 ? mx.z : mn.z);
                    float t = vdot(vsub(k, p), f); if (t > best) best = t;
                }
                cull = best < -5.f;
            }
            static uint32_t s_n, s_c, s_rep;
            s_n++; if (cull) s_c++;
            if (s_n >= 20000u && s_rep < 4) { s_rep++; logs("cull: "); logn(s_c); logs(" of "); logn(s_n); logs(" world batch draws skipped; cam "); logn((uint32_t)(int32_t)p.x); logs(","); logn((uint32_t)(int32_t)p.y); logs("\r\n"); flush_log(); s_n = s_c = 0; }
            if (cull) { g_pf_skip++; ctx.eax = 0; ctx.esp += 4u; return; }
        }
    }
    // v96: the v94 / v95 shadow cap is gone: v95's log showed level drawing was never the cost of a shatter (the physics was: PymTech
    // Lab v27 makes fewer pieces)
    g_pf_draw++;
    {   // v92: Alex's walk-through wooden "wall" in the lab: every big batch that IS drawn is logged once (box in dm +100000; tag = min z)
        static uint32_t s_seen[96]; static int s_ns = 0;
        if (gptr(b) && s_ns < 96) {
            float x0 = X86_MEMF32(b + 0x20u), y0 = X86_MEMF32(b + 0x24u), z0 = X86_MEMF32(b + 0x28u), x1 = X86_MEMF32(b + 0x30u), y1 = X86_MEMF32(b + 0x34u), z1 = X86_MEMF32(b + 0x38u);
            bool big = (z0 > -40000.f && z1 - z0 > 12.f) || x1 - x0 > 40.f || y1 - y0 > 40.f || z0 <= -40000.f;
            bool seen = false; for (int i = 0; i < s_ns; i++) seen = seen || s_seen[i] == b;
            if (big && !seen) {
                s_seen[s_ns++] = b; bool wd = false;
                if (g_cron) for (uint32_t i = 0; i < 256u && g_cr[i].hi; i++) if (b >= g_cr[i].lo && b < g_cr[i].hi && !((b - g_cr[i].lo) & 0x7Fu)) { wd = true; break; }
                int cp = pym_campl(base, g_view);
                logs("drawn big batch "); logx(b); logs(wd ? " (world)" : " (NOT world)"); logs(" camera place "); logn((uint32_t)(cp + 100)); logs(" (+100) box ");
                float v[6] = { x0, y0, z0, x1, y1, z1 }; for (int k = 0; k < 6; k++) { logn((uint32_t)(int)(v[k] * 10.f + 100000.f)); logs(k < 5 ? "," : ""); }
                logs(" head "); logx(X86_MEM32(b)); logs(" "); logx(X86_MEM32(b + 4u)); logs("\r\n"); flush_log();
            }
        }
    }
    unsigned long long pf0 = __builtin_ia32_rdtsc();
    __imp__sub_001CE690(ctx, base);
    unsigned long long pf1 = __builtin_ia32_rdtsc() - pf0; g_pf_bt += pf1;
    { uint32_t i = 0; for (; i < g_pfbn; i++) if (g_pfb[i].b == b) break;
      if (i == g_pfbn && g_pfbn < 512u) { g_pfb[i].b = b; g_pfb[i].calls = 0; g_pfb[i].ticks = 0; g_pfbn++; }
      if (i < g_pfbn) { g_pfb[i].calls++; g_pfb[i].ticks += pf1; } }
}

// ---- v32: on our big levels every portal passes (the camera can be kilometres from the portal box, and sub_000A9FF0 also drops portals
// past the far plane), so every sector is visible and the batch culling above decides what is drawn.
// sub_000AA820: portal facing test, this = portal, (view) ret 4. sub_000A9FF0: portal clip, this = portal, (view, parent rect*, out rect*) ret 0xC.
// v38: on our big levels the camera's near plane is 0.01 m with the far plane at 6500 m, so the depth buffer can't separate surfaces
// a metre apart in the distance (flickering facades, water through streets). Push the near plane out to NEAR_MIN.
static const float NEAR_MIN = 0.5f;
static void near_fix(uint8_t* base, uint32_t v) {
    float n = X86_MEMF32(v + 0x288u), f = X86_MEMF32(v + 0x28Cu);
    static int s_nl;
    if (s_nl < 6 && n != NEAR_MIN) { s_nl++; logs("near: was "); logn((uint32_t)(n > 0.f && n < 1e6f ? n * 1000.f : 0.f)); logs(" mm, far "); logn((uint32_t)(f > 0.f && f < 4e9f ? f : 0.f)); logs(" m -> 500 mm\r\n"); flush_log(); }
    if (n > 0.f && n < NEAR_MIN && f > 100.f) X86_MEMF32(v + 0x288u) = NEAR_MIN;
}
X86_EXTERN_FUNC(__imp__sub_000AA820);
X86_EXTERN_FUNC(__imp__sub_000A9FF0);
X86_FUNC(sub_000AA820) { g_gb = base;
    cull_scan(base);
    { uint32_t v = X86_MEM32(ctx.esp + 4u); if (gptr(v)) { g_view = v; view_note(v); if (g_cron) near_fix(base, v); } }
    // v37: back on (with every sector visible, the batch culling below has to work: it now gets the view from here)
    if (g_cron) { ctx.eax = 1; ctx.esp += 8u; return; }
    __imp__sub_000AA820(ctx, base);
}
X86_FUNC(sub_000A9FF0) { g_gb = base;
    cull_scan(base);
    { uint32_t v = X86_MEM32(ctx.esp + 4u); if (gptr(v)) { g_view = v; view_note(v); } }
    if (g_cron) {
        uint32_t par = X86_MEM32(ctx.esp + 8u), out = X86_MEM32(ctx.esp + 12u);
        for (uint32_t i = 0; i < 16u; i += 4u) X86_MEM32(out + i) = X86_MEM32(par + i);
        ctx.eax = 1; ctx.esp += 16u; return;
    }
    __imp__sub_000A9FF0(ctx, base);
}


// ---- baton return (GameCube batonreturn.s), v48: a THROWRETURN character's club skips to its event 0x53 off a fighter, as off a prop ----
X86_EXTERN_FUNC(__imp__sub_000D1AD0);  // a thrown club's hit: this(ecx) = club, [club+0xF4] the thrower; GameCube fn_800E7A4C
X86_EXTERN_FUNC(__imp__sub_000D1340);  // its fighter hit, called only from there; GameCube fn_800E6D54
X86_EXTERN_FUNC(sub_0020C600);         // a motion's event time: this(ecx) = motion, (type), result in st0
static uint32_t g_ret_club = 0; static int g_ret_hit = 0, g_ret_logged = 0;
static int pc_of(uint8_t* base, uint32_t actor) {   // the actor's character in g_pc, by its entity name
    for (uint32_t o = 0; o < 0x800u; o += 4) {
        if (X86_MEM8(actor + o) != 'p' || X86_MEM8(actor + o + 1) != 'l' || X86_MEM8(actor + o + 2) != 'r' || X86_MEM8(actor + o + 3) != '_') continue;
        char t[40], a[40], b[40]; int n = 0;
        for (; n < 31; n++) { t[n] = (char)X86_MEM8(actor + o + (uint32_t)n); if (!t[n]) break; }
        t[n] = 0;
        for (uint32_t c = 0; c < g_npc; c++) {
            put_name((uint8_t*)a, "plr_", g_pc[c].internal, 0); a[31] = 0;
            put_name((uint8_t*)b, "plr_alt", g_pc[c].internal, 1); b[31] = 0;
            if (ieq(t, a) || ieq(t, b)) return (int)c;
        }
        return -1;
    }
    return -1;
}
static void throw_return(X86Context& ctx, uint8_t* base, uint32_t club) {
    uint32_t actor = X86_MEM32(club + 0xF4u);
    if (!actor || !(X86_MEM32(actor + 0x318u) & 0x20000000u)) return;
    int c = pc_of(base, actor);
    if (c < 0 || !g_pc[c].ret) return;
    uint32_t m = X86_MEM32(actor + 0x1CCu), t = m ? X86_MEM32(m + 0xB8u) : 0u, motion = t ? X86_MEM32(t + 0x48u) : 0u;
    if (!motion) return;
    uint32_t st = X86_MEM32(t + 0x44u);
    if (st != 0x33u && st != 0x36u) return;
    uint32_t anim = t + 0x2Cu, type = 0x53u; float at = 0.f;
    gcall(ctx, base, sub_0020C600, 0, motion, &type, 1, &at);
    if (!(at >= X86_MEMF32(anim + 4u))) return;
    uint32_t bits; __builtin_memcpy(&bits, &at, 4);
    gcall(ctx, base, sub_0020CA00, 0, anim, &bits, 1);
    if (g_ret_logged < 4) { g_ret_logged++; logs("baton return: actor "); logn(actor); logs("'s club comes back off a fighter (motion "); logn(st); logs(")\r\n"); flush_log(); }
}
X86_FUNC(sub_000D1340) { g_gb = base;
    if (g_ret_club && ctx.ecx == g_ret_club) g_ret_hit = 1;
    __imp__sub_000D1340(ctx, base);
}
X86_FUNC(sub_000D1AD0) { g_gb = base;
    uint32_t club = ctx.ecx, was = g_ret_club; int hit = g_ret_hit;
    g_ret_club = g_retn ? club : 0; g_ret_hit = 0;
    __imp__sub_000D1AD0(ctx, base);
    int fighter = g_ret_hit;
    g_ret_club = was; g_ret_hit = hit;
    if (fighter) throw_return(ctx, base, club);
}

// ---- air throw (GameCube airthrow.s), v48: an AIRTHROW character's super jump attack (0x3B) aims at the nearest fighter ----
X86_EXTERN_FUNC(__imp__sub_000CE160);  // a controller starts an attack: this(ecx) = controller, (motion, retarget) ret 8, 1 if started; GameCube fn_800DDCB4
X86_EXTERN_FUNC(__imp__sub_000C6E40);  // the aim pose: this(ecx) = animator + 0x94, (up clip, down clip, amount, 0, 0); GameCube fn_804470BC
X86_EXTERN_FUNC(sub_000936E0);         // a motion set's clip: this(ecx) = set, (state, 0, -1.f); GameCube fn_8008FCEC
X86_EXTERN_FUNC(sub_00207860);         // asin (cdecl f32), result in st0
X86_EXTERN_FUNC(sub_000B83E0);         // a controller's target: this(ecx) = controller, (target, 1); GameCube fn_800C98BC
X86_EXTERN_FUNC(sub_0004CD60);         // an actor turns to a point: this(ecx) = actor, (position*); GameCube fn_8005A828
X86_EXTERN_FUNC(sub_000BF8C0);         // an axis's settle: this(ecx) = axis, (f32, f32)
static const uint32_t AIR_MOTION = 0x3Bu, AIR_CLEAR = 0x7Fu, AIM_SCALE = 0x411688u, NO_EVENT = 0x40B3CCu;
static int g_aimed = 0, g_air_logged = 0;
static uint32_t g_air[4];   // actors whose air-throw aim is on until event 0x7F
static uint32_t animator(uint8_t* base, uint32_t actor) { uint32_t m = X86_MEM32(actor + 0x1CCu); return gptr(m) ? X86_MEM32(m + 0xB8u) : 0u; }
static void clear_aim(X86Context& ctx, uint8_t* base, uint32_t actor) {
    uint32_t an = animator(base, actor);
    if (!gptr(an)) return;
    uint32_t axis = an + 0x94u, zero[2] = { 0u, 0u };
    X86_MEM16(axis + 8u) = 0;
    if (X86_MEM32(axis)) X86_MEM32(axis) = 0;
    gcall(ctx, base, sub_000BF8C0, 0, axis, zero, 2);
}
static uint32_t nearest(uint8_t* base, uint32_t actor) {
    uint32_t now = X86_MEM32(CLOCK), best = 0; float bd = 3.4e38f;
    V3 at = gv3(base, actor + 0xC0u);
    for (int i = 0; i < 8; i++) {
        uint32_t o = g_chars[i];
        if (!o || o == actor || now - g_chars_seen[i] > 500u) continue;
        V3 p = gv3(base, o + 0xC0u); float d = (p.x - at.x) * (p.x - at.x) + (p.y - at.y) * (p.y - at.y) + (p.z - at.z) * (p.z - at.z);
        if (d < bd) { bd = d; best = o; }
    }
    return best;
}
static void air_aim(X86Context& ctx, uint8_t* base, uint32_t ctrl, uint32_t actor, float drop) {
    uint32_t opp = nearest(base, actor);
    if (!opp) { clear_aim(ctx, base, actor); return; }
    uint32_t t[2] = { opp, 1u }, pos = opp + 0xC0u;
    gcall(ctx, base, sub_000B83E0, 0, ctrl, t, 2);
    gcall(ctx, base, sub_0004CD60, 0, actor, &pos, 1);
    uint32_t set = X86_MEM32(actor + 0x1D0u), an = animator(base, actor);
    if (!gptr(set) || !gptr(an)) return;
    uint32_t q[3] = { 0x12Eu, 0u, 0xBF800000u };
    uint32_t up = gcall(ctx, base, sub_000936E0, 0, set, q, 3);
    q[0] = 0x12Fu;
    uint32_t down = gcall(ctx, base, sub_000936E0, 0, set, q, 3);
    if (!up || !down) return;
    V3 d = v3(X86_MEMF32(pos) - X86_MEMF32(actor + 0xC0u), X86_MEMF32(pos + 4u) - X86_MEMF32(actor + 0xC4u), X86_MEMF32(pos + 8u) - X86_MEMF32(actor + 0xC8u) - drop), u;
    if (vunit(&u, d) <= 0.f) return;
    uint32_t zb; __builtin_memcpy(&zb, &u.z, 4);
    float deg = 0.f;
    gcall(ctx, base, sub_00207860, 0, 0, &zb, 1, &deg);
    float k = deg * X86_MEMF32(AIM_SCALE); uint32_t kb; __builtin_memcpy(&kb, &k, 4);
    uint32_t a[5] = { up, down, kb, 0u, 0u };
    gcall(ctx, base, __imp__sub_000C6E40, 0, an + 0x94u, a, 5);
    int slot = 3;
    for (int i = 3; i >= 0; i--) if (!g_air[i]) slot = i;
    for (int i = 0; i < 4; i++) if (g_air[i] == actor) slot = i;
    g_air[slot] = actor;
    if (g_air_logged < 4) { g_air_logged++; logs("air throw: actor "); logn(actor); logs(" aims at actor "); logn(opp); logs("\r\n"); flush_log(); }
}
X86_FUNC(sub_000C6E40) { g_gb = base; g_aimed = 1; __imp__sub_000C6E40(ctx, base); }
X86_FUNC(sub_000CE160) { g_gb = base;
    uint32_t ctrl = ctx.ecx, motion = X86_MEM32(ctx.esp + 4u), actor = g_airn && gptr(ctrl) ? X86_MEM32(ctrl + 0xF4u) : 0u;
    int c = gptr(actor) ? pc_of(base, actor) : -1;
    if (c >= 0 && !g_pc[c].air) c = -1;
    int was = g_aimed; g_aimed = 0;
    __imp__sub_000CE160(ctx, base);
    int aimed = g_aimed; g_aimed = was;
    if (c < 0 || ctx.eax != 1u || aimed) return;
    X86Context keep = ctx;
    if (motion == AIR_MOTION) air_aim(ctx, base, ctrl, actor, g_pc[c].drop);
    else clear_aim(ctx, base, actor);
    ctx = keep;
}
static void air_tick(X86Context& ctx, uint8_t* base, uint32_t actor) {
    int k = -1;
    for (int i = 0; i < 4; i++) if (g_air[i] == actor) k = i;
    if (k < 0) return;
    uint32_t an = animator(base, actor), motion = gptr(an) ? X86_MEM32(an + 0x48u) : 0u;
    int done = !motion || X86_MEM32(an + 0x44u) != AIR_MOTION;
    if (!done) {
        uint32_t ev = AIR_CLEAR; float at = 0.f;
        gcall(ctx, base, sub_0020C600, 0, motion, &ev, 1, &at);
        done = at != X86_MEMF32(NO_EVENT) && X86_MEMF32(an + 0x2Cu + 4u) >= at;
    }
    if (!done) return;
    g_air[k] = 0;
    clear_aim(ctx, base, actor);
}

// ---- shield throw (GameCube shield.s), v48: the shield flies off the arm, comes back (fly-back) or bounces (physics) ----
// mods\characters\shield.bin (ImperfectLab): u32 count, then entries of 0xDC bytes as main.dol's shield table (little-endian):
// entity names @0/@0x20, templates @0x40/@0x60, return effect @0x80, u8 bone/fly-back/nodes/marker @0xA0, f32 chest, radius,
// u32 min ms, f32 speed, out, u32 out ms, life ms, f32 blocking, hit, bind[3], throw speed, bounce.
// Projectile (as GameCube +0x10): flags +0x2A0 (0x800 hit, 0x4000 stick), damage +0x2A8, velocity +0x2E0, Havok body [+0x198],
// entity id +0x34, removed +0x3C & 0x1000000, position +0xC0.
X86_EXTERN_FUNC(__imp__sub_00046650);  // spawn a template (cdecl template, matrix*, actor, ...), the entity; GameCube fn_800503B8
X86_EXTERN_FUNC(__imp__sub_000A4E20);  // a projectile's steering: this(ecx) = projectile; GameCube fn_8009F51C
X86_EXTERN_FUNC(__imp__sub_000A4930);  // a projectile's hit: this(ecx) = projectile, (victim, a, b) ret 0xC; GameCube fn_8009FF54
X86_EXTERN_FUNC(__imp__sub_00069B10);  // the damage an actor takes (cdecl actor, a, b, c, damage, d), result in st0; GameCube fn_8007E698
X86_EXTERN_FUNC(sub_000DCFC0);         // a template by name (cdecl name, 0); GameCube fn_800FD5FC
X86_EXTERN_FUNC(sub_000ABAC0);         // remove an entity: this(ecx) = entity, (a, b); GameCube fn_800AE398
X86_EXTERN_FUNC(sub_00052F50);         // an entity's velocity: this(ecx) = entity, (out*), 1 with a body; GameCube fn_80067050
X86_EXTERN_FUNC(sub_002D3610);         // wake a Havok body: this(ecx) = body
static const uint32_t SH_ENTRY = 0xDCu, SH_AWAY = 1u, SH_BACK = 2u, SH_DIR = 4u, SH_GAP = 250u, SH_REMOVED = 0x1000000u;
static uint8_t g_sh[MAX_NEW][0xDC];
static uint32_t g_shmem = 0, g_shtpl[MAX_NEW][2];
struct ShSlot { uint32_t actor, id, flags, start, hit, hit_ms, seen; int entry; V3 dir, from; };
static ShSlot g_ss[4];
static int g_sh_logged = 0;
static float shf(int e, uint32_t o) { float v; __builtin_memcpy(&v, &g_sh[e][o], 4); return v; }
static uint32_t shu(int e, uint32_t o) { uint32_t v; __builtin_memcpy(&v, &g_sh[e][o], 4); return v; }
static uint32_t sh_guest_name(int e, uint32_t o) { return g_shmem + 0x40u + SH_ENTRY * (uint32_t)e + o; }   // a name in guest memory
static void shield_init() {
    char p[700]; path(p, "mods\\characters\\shield.bin");
    void* h = CreateFileA(p, 0x80000000u, 1, 0, 3, 0x80, 0);
    if (h == (void*)~(uintptr_t)0) return;
    static uint8_t buf[4 + MAX_NEW * 0xDC]; uint32_t got = 0;
    ReadFile(h, buf, sizeof(buf), &got, 0); CloseHandle(h);
    if (got < 4) return;
    uint32_t n = le32r(buf);
    for (uint32_t i = 0; i < n && i < MAX_NEW && 4u + SH_ENTRY * (i + 1) <= got; i++) {
        for (uint32_t k = 0; k < SH_ENTRY; k++) g_sh[i][k] = buf[4 + SH_ENTRY * i + k];
        for (uint32_t k = 0x1F; k < 0xA0; k += 0x20) g_sh[i][k] = 0;
        g_shtpl[i][0] = g_shtpl[i][1] = 0;
        g_shn++;
        logs("shield: "); logs((const char*)&g_sh[i][0]); logs(g_sh[i][0xA1] ? " (fly-back)" : " (physics)"); logs(" template "); logs((const char*)&g_sh[i][0x40]); logs("\r\n");
    }
}
static int sh_entry(uint8_t* base, uint32_t actor) {
    for (uint32_t o = 0; o < 0x800u; o += 4) {
        if (X86_MEM8(actor + o) != 'p' || X86_MEM8(actor + o + 1) != 'l' || X86_MEM8(actor + o + 2) != 'r' || X86_MEM8(actor + o + 3) != '_') continue;
        char t[40]; int n = 0;
        for (; n < 31; n++) { t[n] = (char)X86_MEM8(actor + o + (uint32_t)n); if (!t[n]) break; }
        t[n] = 0;
        for (int e = 0; e < g_shn; e++) if (ieq(t, (const char*)&g_sh[e][0]) || ieq(t, (const char*)&g_sh[e][0x20])) return e;
        return -1;
    }
    return -1;
}
// the actor's slot, or a new one for it when it has a shield (make)
static ShSlot* sh_slot(uint8_t* base, uint32_t actor, int make) {
    uint32_t now = X86_MEM32(CLOCK);
    for (int i = 0; i < 4; i++) if (g_ss[i].actor == actor) { g_ss[i].seen = now; return g_ss[i].entry >= 0 ? &g_ss[i] : 0; }
    if (!make) return 0;
    int k = -1;
    for (int i = 0; i < 4 && k < 0; i++) if (!g_ss[i].actor || now - g_ss[i].seen > 2000u) k = i;
    if (k < 0) return 0;
    ShSlot& s = g_ss[k];
    s.actor = actor; s.entry = sh_entry(base, actor); s.id = s.flags = s.hit = s.hit_ms = 0; s.seen = now;
    if (s.entry >= 0 && g_sh_logged < 6) { g_sh_logged++; logs("shield: actor "); logn(actor); logs(" has the shield of "); logs((const char*)&g_sh[s.entry][0]); logs("\r\n"); flush_log(); }
    return s.entry >= 0 ? &s : 0;
}
static int shield_away(uint8_t* base, uint32_t actor) { ShSlot* s = g_shn ? sh_slot(base, actor, 1) : 0; return s && (s->flags & SH_AWAY); }
static void shield_release(uint32_t actor) { for (int i = 0; i < 4; i++) if (g_ss[i].actor == actor) g_ss[i].actor = 0; }
static ShSlot* sh_of_projectile(uint8_t* base, uint32_t proj) {
    uint32_t id = X86_MEM32(proj + 0x34u);
    for (int i = 0; i < 4; i++) if (g_ss[i].actor && (g_ss[i].flags & SH_AWAY) && g_ss[i].id == id) return &g_ss[i];
    return 0;
}
static int sh_vel(X86Context& ctx, uint8_t* base, uint32_t e, V3* v) {
    uint32_t out = g_shmem + 0x10u;
    if (!gcall(ctx, base, sub_00052F50, 0, e, &out, 1)) return 0;
    *v = gv3(base, out);
    return 1;
}
static void sh_set_vel(X86Context& ctx, uint8_t* base, uint32_t e, V3 v) {
    uint32_t body = X86_MEM32(e + 0x198u);
    if (!gptr(body)) { pv3(base, e + 0x2E0u, v); return; }
    uint32_t mo = X86_MEM32(body + 0x50u), vec = g_shmem;
    if (!gptr(mo)) return;
    pv3(base, vec, v); X86_MEMF32(vec + 12u) = 0.f;
    gcall(ctx, base, sub_002D3610, 0, body, 0, 0);
    gcall(ctx, base, 0, X86_MEM32(X86_MEM32(mo) + 0x54u), mo, &vec, 1);
}
static V3 sh_reach(uint8_t* base, uint32_t actor, int e, uint32_t proj) {   // from the shield to the actor's chest
    V3 a = gv3(base, actor + 0xC0u), p = gv3(base, proj + 0xC0u);
    return v3(a.x - p.x, a.y - p.y, a.z + shf(e, 0xA4) - p.z);
}
static void sh_steer(X86Context& ctx, uint8_t* base, uint32_t actor, ShSlot& s, uint32_t proj, uint32_t ms) {
    int e = s.entry;
    if (!(s.flags & SH_BACK)) {
        V3 v, u;
        if (!(s.flags & SH_DIR) && sh_vel(ctx, base, proj, &v) && vunit(&u, v) > 1e-3f) { s.dir = u; s.flags |= SH_DIR; }
        V3 p = gv3(base, proj + 0xC0u), d = v3(p.x - s.from.x, p.y - s.from.y, p.z - s.from.z);
        float out = shf(e, 0xB4);
        int back = (X86_MEM32(proj + 0x2A0u) & 0x800u) || ms >= shu(e, 0xB8) || vdot(d, d) >= out * out;
        if (!back) {
            if (!(s.flags & SH_DIR) || !sh_vel(ctx, base, proj, &v) || vdot(v, s.dir) >= 0.f) return;
        }
        s.flags |= SH_BACK;
        X86_MEMF32(proj + 0x2A8u) = 0.f;
    }
    V3 u;
    if (vunit(&u, sh_reach(base, actor, e, proj)) <= 1e-3f) return;
    float k = shf(e, 0xB0);
    sh_set_vel(ctx, base, proj, v3(u.x * k, u.y * k, u.z * k));
}
static void shield_tick(X86Context& ctx, uint8_t* base, uint32_t actor) {
    if (!g_shn) return;
    ShSlot* s = sh_slot(base, actor, 1);
    if (!s || !(s->flags & SH_AWAY)) return;
    int e = s->entry, sparkle = 1;
    uint32_t h = s->id, proj = gcall(ctx, base, __imp__sub_000AB770, 0, 0, &h, 1), now = X86_MEM32(CLOCK);
    if (gptr(proj) && !(X86_MEM32(proj + 0x3Cu) & SH_REMOVED)) {
        uint32_t ms = now - s->start;
        if (ms < shu(e, 0xBC)) {
            if (ms >= shu(e, 0xAC)) {
                V3 d = sh_reach(base, actor, e, proj); float r = shf(e, 0xA8);
                if (vdot(d, d) <= r * r) sparkle = 0;
            }
            if (sparkle) { if (g_sh[e][0xA1]) sh_steer(ctx, base, actor, *s, proj, ms); return; }
        }
        uint32_t z[2] = { 0u, 0u };
        gcall(ctx, base, sub_000ABAC0, 0, proj, z, 2);
    }
    s->id = 0; s->flags = 0;
    if (sparkle) {
        uint32_t a[3] = { sh_guest_name(e, 0x80), 0x15u, g_sh[e][0xA3] };
        uint32_t fx = gcall(ctx, base, sub_00214300, 0, actor, a, 3);
        if (gptr(fx)) gcall(ctx, base, 0, X86_MEM32(X86_MEM32(fx) + 0xE0u), fx, 0, 0);
    }
    if (g_sh_logged < 12) { g_sh_logged++; logs(sparkle ? "shield: back on the arm (lost)\r\n" : "shield: caught\r\n"); flush_log(); }
}
// the prop bone's skin matrix shrunk to its bind point while the shield is away
static void shield_pose(uint8_t* base, uint32_t model, uint32_t actor) {
    ShSlot* s = sh_slot(base, actor, 1);
    if (!s || !(s->flags & SH_AWAY)) return;
    int e = s->entry;
    uint32_t sk = X86_MEM32(model);
    if (!gptr(sk) || X86_MEM8(sk + 9u) < g_sh[e][0xA2]) return;
    uint32_t m = X86_MEM32(model + 0x64u) + 64u * g_sh[e][0xA0];
    float b0 = shf(e, 0xC8), b1 = shf(e, 0xCC), b2 = shf(e, 0xD0);
    for (uint32_t c = 0; c < 12u; c += 4u) {
        float t = X86_MEMF32(m + c) * b0 + X86_MEMF32(m + 0x10u + c) * b1 + X86_MEMF32(m + 0x20u + c) * b2;
        X86_MEMF32(m + 0x30u + c) = t * (1.f - 1e-4f) + X86_MEMF32(m + 0x30u + c);
    }
    for (uint32_t r = 0; r < 3u; r++) for (uint32_t c = 0; c < 12u; c += 4u) X86_MEMF32(m + 0x10u * r + c) *= 1e-4f;
}
X86_FUNC(sub_00046650) { g_gb = base;
    uint32_t tpl = X86_MEM32(ctx.esp + 4u), mat = X86_MEM32(ctx.esp + 8u), actor = X86_MEM32(ctx.esp + 12u);
    __imp__sub_00046650(ctx, base);
    uint32_t proj = ctx.eax;
    if (!g_shn || !gptr(proj) || !gptr(actor) || mat < 0x10000u) return;   // the matrix is on the guest stack, which gptr refuses
    ShSlot* s = sh_slot(base, actor, 1);
    if (!s) return;
    int e = s->entry;
    if (!g_shmem) { g_shmem = guest_malloc(ctx, base, 0x40u + SH_ENTRY * MAX_NEW + 16u); if (!g_shmem) return; g_shmem = (g_shmem + 15u) & ~15u;
        for (int i = 0; i < g_shn; i++) for (uint32_t k = 0; k < SH_ENTRY; k++) X86_MEM8(g_shmem + 0x40u + SH_ENTRY * (uint32_t)i + k) = g_sh[i][k]; }
    for (int j = 0; j < 2; j++) if (!g_shtpl[e][j]) { uint32_t a[2] = { sh_guest_name(e, 0x40u + 0x20u * (uint32_t)j), 0u }; g_shtpl[e][j] = gcall(ctx, base, sub_000DCFC0, 0, 0, a, 2); }
    if (tpl != g_shtpl[e][0] && tpl != g_shtpl[e][1]) return;
    X86Context keep = ctx;
    s->id = X86_MEM32(proj + 0x34u); s->start = X86_MEM32(CLOCK); s->hit = 0;
    s->from = gv3(base, proj + 0xC0u);
    s->dir = gv3(base, mat + 0x10u);
    s->flags = SH_AWAY | SH_DIR;
    float k = shf(e, 0xD4);
    sh_set_vel(ctx, base, proj, v3(s->dir.x * k, s->dir.y * k, s->dir.z * k));
    ctx = keep;
    if (g_sh_logged < 12) { g_sh_logged++; logs("shield: thrown\r\n"); flush_log(); }
}
// a flying shield that has hit keeps moving (GameCube SHIELD_FREEZE: only a stuck projectile stops)
X86_FUNC(sub_000A4E20) { g_gb = base;
    uint32_t proj = ctx.ecx, f = g_shn && gptr(proj) ? X86_MEM32(proj + 0x2A0u) : 0u;
    int lift = (f & 0x800u) && !(f & 0x4000u) && sh_of_projectile(base, proj);
    if (lift) X86_MEM32(proj + 0x2A0u) = f & ~0x800u;
    __imp__sub_000A4E20(ctx, base);
    if (lift) X86_MEM32(proj + 0x2A0u) |= 0x800u;
}
// physics mode: the shield bounces off a fighter, whose body it would pass through
X86_FUNC(sub_000A4930) { g_gb = base;
    uint32_t proj = ctx.ecx, victim = X86_MEM32(ctx.esp + 4u);
    // v194: a grenade explodes upright on any hit; flag 4 only for the hit, as the world contact reads it too (first bounce)
    int any = (g_gren_any || g_props_any) && gptr(proj) && X86_MEM8(proj + 0x10u) == 4u && !(X86_MEM32(proj + 0x2A0u) & 0x400004u) && gr_entry(base, proj) >= 0;
    if (any) { X86_MEM32(proj + 0x2A0u) |= 4u; gr_upright(base, proj); }
    __imp__sub_000A4930(ctx, base);
    if (any && !(X86_MEM32(proj + 0x2A0u) & 0x400000u)) X86_MEM32(proj + 0x2A0u) &= ~4u;
    if (!g_shn || !gptr(proj) || !gptr(victim)) return;
    uint8_t kind = X86_MEM8(victim + 0x10u);
    if ((kind != 0 && kind != 7) || !gptr(X86_MEM32(victim + 0x3ECu))) return;
    ShSlot* s = sh_of_projectile(base, proj);
    if (!s || g_sh[s->entry][0xA1]) return;
    uint32_t now = X86_MEM32(CLOCK);
    if (s->hit == victim && now - s->hit_ms < SH_GAP) return;
    s->hit = victim; s->hit_ms = now;
    X86Context keep = ctx;
    V3 v, n, p = gv3(base, proj + 0xC0u), q = gv3(base, victim + 0xC0u);
    if (sh_vel(ctx, base, proj, &v)) {
        float a = 0.f; int ok = vunit(&n, v3(p.x - q.x, p.y - q.y, 0.f)) > 1e-3f;
        if (ok) a = v.x * n.x + v.y * n.y;
        if (!ok || a >= 0.f) { ok = vunit(&n, v3(-v.x, -v.y, 0.f)) > 1e-3f; if (ok) a = v.x * n.x + v.y * n.y; }   // already past the middle: straight back
        if (ok) {
            float k = shf(s->entry, 0xD8);
            sh_set_vel(ctx, base, proj, v3((v.x - 2.f * a * n.x) * k, (v.y - 2.f * a * n.y) * k, v.z * k));
        }
    }
    ctx = keep;
}
// while the shield is on the arm, damage taken is the entry's share (blocking's while blocking)
X86_FUNC(sub_00069B10) { g_gb = base;
    uint32_t actor = X86_MEM32(ctx.esp + 4u);
    __imp__sub_00069B10(ctx, base);
    if (!g_shn || !gptr(actor)) return;
    ShSlot* s = sh_slot(base, actor, 0);
    if (!s || (s->flags & SH_AWAY)) return;
    uint32_t c = X86_MEM32(actor + 0x3ECu);
    X87_ST(0) = X87_ST(0) * shf(s->entry, gptr(c) && (X86_MEM32(c + 0x28u) & 0x100u) ? 0xC0u : 0xC4u);
}

// ---- gliding (GameCube glide.s), v49: flight that can't climb, for actors with ability 0x80000 (+0x318) ----
// The installer's glide.cpp edits the ground state (sub_000BBA10), Flying's up/down (sub_000C12D0) and Flying (sub_000C6190).
X86_EXTERN_FUNC(__imp__sub_000B8A40);  // may take off: this(ecx) = controller; GameCube fn_800CBF20
X86_EXTERN_FUNC(sub_00056130);         // set an entity's velocity: this(ecx) = entity, (in*); GameCube fn_80065CB0
static uint32_t g_glmem = 0;   // guest: velocity @0, stick @0x10
static int glides(uint8_t* base, uint32_t actor) { return actor && (X86_MEM32(actor + 0x318u) & 0x80000u); }   // every caller's game code reads it too
static int gl_scratch(X86Context& ctx, uint8_t* base) {
    if (!g_glmem) { g_glmem = guest_malloc(ctx, base, 0x30u); if (g_glmem) g_glmem = (g_glmem + 15u) & ~15u; }
    return g_glmem != 0;
}
static float gl_field(uint8_t* base, uint32_t actor, uint32_t f) {
    uint32_t t = X86_MEM32(actor + 0x184u); if (!gptr(t)) return 0.f;
    uint32_t p = X86_MEM32(X86_MEM32(t + 0x24u) + (f * 9u + X86_MEM32(actor + 0x188u)) * 4u + 8u);
    return gptr(p) ? X86_MEMF32(p) : 0.f;
}
extern "C" int glide_on(uint8_t* base, uint32_t ctrl) { return glides(base, X86_MEM32(ctrl + 0xF4u)); }
// Fly shares L with the super run and wall run, so a glider takes off only in the air and not while rising
X86_FUNC(sub_000B8A40) { g_gb = base;
    uint32_t ctrl = ctx.ecx;
    __imp__sub_000B8A40(ctx, base);
    uint32_t actor = X86_MEM32(ctrl + 0xF4u);
    if (!ctx.eax || !glides(base, actor) || !gl_scratch(ctx, base)) return;
    uint32_t r = ctx.eax, v = g_glmem, probe = 0x3E19999Au;
    if (gcall(ctx, base, sub_00052F50, 0, actor, &v, 1) && X86_MEMF32(v + 8u) > 0.f) r = 0;
    else if (gcall(ctx, base, 0, X86_MEM32(X86_MEM32(actor) + 0xE8u), actor, &probe, 1)) r = 0;
    ctx.eax = r;
}
// a glider's super shot (motion 0x63) flies on: facing x field 201 x the stick (clamped to 1), up/down kept
extern "C" int glide_super(X86Context& ctx, uint8_t* base, uint32_t ctrl) {
    uint32_t actor = X86_MEM32(ctrl + 0xF4u);
    if (!glides(base, actor)) return 0;
    uint32_t m = X86_MEM32(actor + 0x1CCu), t = gptr(m) ? X86_MEM32(m + 0xB8u) : 0u;
    if (!gptr(t) || !X86_MEM32(t + 0x48u) || X86_MEM32(t + 0x44u) != 0x63u || !gl_scratch(ctx, base)) return 0;
    float mag = 0.f; uint32_t pad = X86_MEM32(ctrl + 0x1C4u);
    if (gptr(pad)) { uint32_t a[2] = { 0u, g_glmem + 0x10u }; gcall(ctx, base, 0, X86_MEM32(X86_MEM32(pad) + 0x34u), pad, a, 2, &mag); }
    if (!(mag > 0.f)) mag = 0.f; else if (mag > 1.f) mag = 1.f;
    float s = gl_field(base, actor, 201u) * mag;
    uint32_t v = g_glmem;
    if (!gcall(ctx, base, sub_00052F50, 0, actor, &v, 1)) return 1;
    X86_MEMF32(v) = X86_MEMF32(actor + 0xA0u) * s;
    X86_MEMF32(v + 4u) = X86_MEMF32(actor + 0xA4u) * s;
    gcall(ctx, base, sub_00056130, 0, actor, &v, 1);
    return 1;
}

// ---- cloth under Z (GameCube zactions.s cloth_update), v50: the installer's cloth.cpp calls cloth_fade in the cloth update (sub_0022E7D0) ----
X86_EXTERN_FUNC(__imp__sub_002140B0);  // an effect's owner fade into +0x40: this(ecx) = effect; GameCube fn_803931DC
// The cloth draw skips only at 0 and a see-through Z keeps the model's alpha at 1, so any fade or live Z fade hides it.
extern "C" void cloth_fade(X86Context& ctx, uint8_t* base, uint32_t fx) {
    gcall(ctx, base, __imp__sub_002140B0, 0, fx, 0, 0);
    uint32_t owner = X86_MEM32(fx + 0x90u);
    int faded = X86_MEMF32(fx + 0x40u) < 1.f;
    for (int i = 0; i < 2 && !faded; i++) faded = owner && g_slot[i].actor == owner && live(ctx, base, g_slot[i]) && g_z[g_slot[i].entry].visible != 1.f;
    if (faded) X86_MEMF32(fx + 0x40u) = 0.f;
}

// ---- cel shading (GameCube cel.s), v197: a charlight material whose texture2 is named cel_* is drawn with mods\Shaders\cel* (installer/shaders/cel.ts) ----
X86_EXTERN_FUNC(__imp__sub_001F95F0);  // charlight's draw: this(ecx) = material
X86_EXTERN_FUNC(__imp__sub_001D69F0);  // a pixel program from its number (cdecl)
X86_EXTERN_FUNC(__imp__sub_001D69B0);  // a vertex program from its number (cdecl)
X86_EXTERN_FUNC(sub_00021880);         // a stage's texture: this(ecx) = stage, (texture) ret 4
X86_EXTERN_FUNC(sub_001D56C0);         // a stage linear and clamped: this(ecx) = stage
X86_EXTERN_FUNC(sub_003961A0);         // one vertex constant: ecx = register, edx = 4 floats
static const uint32_t CEL_PS = 0x493AE8u + 8u * 0x1Au, CEL_VS = 0x4932F0u + 24u * 0x47u, CEL_STAGE2 = 0x493D20u;
// half the key light toward the viewer's upper left and 1/2; the light floor, 1/2, the strip row a facing surface reads, 1
static const float CEL_K[8] = { -0.2736f, 0.3041f, 0.2882f, 0.5f, 0.43922f, 0.5f, 0.484f, 1.0f };
static uint32_t g_cel = 0, g_celmem = 0, g_celps = 0, g_celvs[3][4]; static int g_celbad = 0;
static bool cel_ready(X86Context& ctx, uint8_t* base) {
    if (g_celmem) return true;
    uint32_t g = guest_malloc(ctx, base, 128u); if (!g) return false; g = (g + 15u) & ~15u;
    static const char* const N[4] = { "cel", "celRigid", "celSkinned", "celSkinnedSoft" };
    for (uint32_t k = 0; k < 4u; k++) for (uint32_t i = 0; i < 16u; i++) { X86_MEM8(g + 16u * k + i) = (uint8_t)N[k][i]; if (!N[k][i]) break; }
    for (uint32_t i = 0; i < 8u; i++) { union { float f; uint32_t u; } v; v.f = CEL_K[i]; X86_MEM32(g + 64u + 4u * i) = v.u; }
    g_celmem = g; return true;
}
X86_FUNC(sub_001F95F0) {
    uint32_t t = X86_MEM32(ctx.ecx + 0x1Cu);
    g_cel = !g_celbad && gptr(t) && (X86_MEM32(t + 0x14u) | 0x00202020u) == 0x5f6c6563u && cel_ready(ctx, base) ? t : 0u;
    __imp__sub_001F95F0(ctx, base);
    g_cel = 0;
}
X86_FUNC(sub_001D69B0) {
    uint32_t k = X86_MEM32(ctx.esp + 4u) - 0x47u;
    if (!g_cel || k > 2u) { __imp__sub_001D69B0(ctx, base); return; }
    uint32_t e = CEL_VS + 24u * k, name = X86_MEM32(e), was[4];
    for (uint32_t i = 0; i < 4u; i++) { was[i] = X86_MEM32(e + 8u + 4u * i); X86_MEM32(e + 8u + 4u * i) = g_celvs[k][i]; }
    X86_MEM32(e) = g_celmem + 16u * (k + 1u);
    uint32_t arg = ctx.esp;
    __imp__sub_001D69B0(ctx, base);
    for (uint32_t i = 0; i < 4u; i++) { g_celvs[k][i] = X86_MEM32(e + 8u + 4u * i); X86_MEM32(e + 8u + 4u * i) = was[i]; }
    X86_MEM32(e) = name;
    if (!ctx.eax) { g_celbad = 1; g_cel = 0; logs("cel shading: mods\\Shaders\\cel*.xvu not found, drawn as charlight (run the Turlin Engine installer once)\r\n"); flush_log(); ctx.esp = arg; __imp__sub_001D69B0(ctx, base); }
}
X86_FUNC(sub_001D69F0) {
    if (!g_cel || X86_MEM32(ctx.esp + 4u) != 0x1Au) { __imp__sub_001D69F0(ctx, base); return; }
    X86Context saved = ctx;
    ctx.ecx = CEL_STAGE2; X86_PUSH32(g_cel); X86_PUSH32(0u); sub_00021880(ctx, base);
    ctx = saved; ctx.ecx = CEL_STAGE2; X86_PUSH32(0u); sub_001D56C0(ctx, base);
    ctx = saved; ctx.ecx = 102u; ctx.edx = g_celmem + 64u; X86_PUSH32(0u); sub_003961A0(ctx, base);
    ctx = saved; ctx.ecx = 125u; ctx.edx = g_celmem + 80u; X86_PUSH32(0u); sub_003961A0(ctx, base);
    ctx = saved;
    uint32_t name = X86_MEM32(CEL_PS), ps = X86_MEM32(CEL_PS + 4u);
    X86_MEM32(CEL_PS) = g_celmem; X86_MEM32(CEL_PS + 4u) = g_celps;
    __imp__sub_001D69F0(ctx, base);
    g_celps = X86_MEM32(CEL_PS + 4u); X86_MEM32(CEL_PS) = name; X86_MEM32(CEL_PS + 4u) = ps;
    if (!g_celps) { g_celbad = 1; ctx = saved; logs("cel shading: mods\\Shaders\\cel.xpu not found, drawn as charlight (run the Turlin Engine installer once)\r\n"); flush_log(); __imp__sub_001D69F0(ctx, base); }
}

// ---- enhanced cloth's depth (GameCube cloth.s), v199: an alpha material whose texture is named clothz* writes depth ----
X86_EXTERN_FUNC(__imp__sub_001DDFF0);  // alpha's setup: this(ecx) = material
X86_EXTERN_FUNC(sub_0010D7F0);         // depth test and write on: this(ecx) = render state
X86_EXTERN_FUNC(sub_003923E0);         // one GPU register: ecx = register, edx = value
static const uint32_t CLOTH_STATE = 0x528490u;  // +0 the cached preset, +0x28 alpha test on
X86_FUNC(sub_001DDFF0) {
    uint32_t t = X86_MEM32(ctx.ecx + 0x18u);
    __imp__sub_001DDFF0(ctx, base);
    if (!gptr(t) || (X86_MEM32(t + 0x14u) | 0x20202020u) != 0x746f6c63u || (X86_MEM16(t + 0x18u) | 0x2020u) != 0x7a68u) return;
    gcall(ctx, base, sub_0010D7F0, 0, CLOTH_STATE, 0, 0);
    X86Context saved = ctx;  // skip nearly clear pixels: the cloth has some, and their depth would cut gaps in it
    ctx.ecx = 0x40340u; ctx.edx = 0x40u; X86_PUSH32(0u); sub_003923E0(ctx, base);
    ctx = saved; ctx.ecx = 0x40300u; ctx.edx = 1u; X86_PUSH32(0u); sub_003923E0(ctx, base);
    ctx = saved;
    X86_MEM32(CLOTH_STATE + 0x28u) = 1u;
    X86_MEM32(CLOTH_STATE) = 0u;  // no preset, so the next material sets its own
}

// ---- enhanced cloth as one sheet outside the body (GameCube clothbody.s), v200 ----
// Strips are marked by clothflags: 0x40000000, the piece's first marker << 16, 0x1000 when closed, its points << 8. Once every strip of a
// piece is laid out, shared edges are averaged and points are pushed out of the body's shapes: markers of kind 77, whose matrix rows are
// half the shape's axis, its radius, the spine (zero on a limb) and its middle.
X86_EXTERN_FUNC(__imp__sub_00229E50);  // a cloth's layout: this(ecx) = effect, (info) ret 4; GameCube fn_803C21CC
X86_EXTERN_FUNC(sub_0020A6B0);         // a marker's world matrix: this(ecx) = model, (kind, index, matrix*, actor matrix) ret 0x10, 0 = none
static const uint32_t SHEET_UPDATE = 0x22E894u, SHEET_KIND = 77u, SHEET_POINT = 0x30u;   // the update's return address
static const uint32_t SHEET_OWNERS = 0xD19Du;   // the kinds of thing (+0x10) that have a model, as sub_00216230 checks
enum { SHEET_STRIPS = 24, SHEET_COLS = 8, SHEET_ROWS = 12, SHEET_WIDE = SHEET_STRIPS * (SHEET_COLS - 1) + 1, SHEET_SHAPES = 12 };
struct SheetSlot { uint32_t owner, flags, frame, mask, fx[SHEET_STRIPS]; };
struct SheetPoint { V3 vel, pos; };
struct SheetShape { V3 mid, half; float inv, r2, reach; };
static SheetSlot g_sheet[8];
static SheetPoint g_strip[SHEET_STRIPS][SHEET_COLS][SHEET_ROWS], g_cloth[SHEET_WIDE][SHEET_ROWS];

static V3 sheet_unit(V3 a) { return vmad(v3(0.f, 0.f, 0.f), rsqrt_(vdot(a, a) + R_TINY), a); }
static V3 sheet_get(uint8_t* base, uint32_t at) { return v3(X86_MEMF32(at), X86_MEMF32(at + 4u), X86_MEMF32(at + 8u)); }
static void sheet_put(uint8_t* base, uint32_t at, V3 a) { X86_MEMF32(at) = a.x; X86_MEMF32(at + 4u) = a.y; X86_MEMF32(at + 8u) = a.z; }
static V3 sheet_off(const SheetShape& s, V3 p) {      // from the nearest point of the shape's axis
    V3 d = vsub(p, s.mid); float t = vdot(d, s.half) * s.inv;
    return vmad(d, -(t > 1.f ? 1.f : t < -1.f ? -1.f : t), s.half);
}

// Two strips' shared edge moves to its average, and the rest of each strip less the farther it is.
static void sheet_join(int a, int b, int shared, int cols, int rows) {
    for (int r = 0; r < rows; r++) {
        V3 dv = vsub(g_strip[b][shared][r].vel, g_strip[a][shared][r].vel), dp = vsub(g_strip[b][shared][r].pos, g_strip[a][shared][r].pos);
        for (int c = 0; c < cols; c++) {
            float k = 0.5f * (1.f - (float)(shared ? shared - c : c) / (float)(cols - 1));
            SheetPoint &p = g_strip[a][c][r], &q = g_strip[b][c][r];
            p.vel = vmad(p.vel, k, dv); p.pos = vmad(p.pos, k, dp); q.vel = vmad(q.vel, -k, dv); q.pos = vmad(q.pos, -k, dp);
        }
    }
}

static int sheet_shapes(X86Context& ctx, uint8_t* base, uint32_t owner, SheetShape* out, V3* spine) {
    if (!gptr(owner) || X86_MEM8(owner + 0x10u) > 15u || !(SHEET_OWNERS >> X86_MEM8(owner + 0x10u) & 1u)) return 0;
    uint32_t model = X86_MEM32(owner + 0x1CCu), m = bl_scratch(ctx, base); if (!gptr(model) || !m) return 0;
    int n = 0;
    for (; n < SHEET_SHAPES; n++) {
        uint32_t a[4] = { SHEET_KIND, (uint32_t)n, m, owner + 0x90u };
        if (!gcall(ctx, base, sub_0020A6B0, 0, model, a, 4)) break;
        SheetShape& s = out[n]; V3 radius = sheet_get(base, m + 0x10u), up = sheet_get(base, m + 0x20u);
        s.half = sheet_get(base, m); s.mid = sheet_get(base, m + 0x30u);
        s.inv = 1.f / (vdot(s.half, s.half) + R_TINY); s.r2 = vdot(radius, radius);
        s.reach = __builtin_sqrtf(s.r2) * (vdot(up, up) > R_TINY ? 3.f : 1.f);   // the torso also pulls cloth back out of its far side
        if (!n) *spine = sheet_unit(up);
    }
    return n;
}

static void sheet_hang(X86Context& ctx, uint8_t* base, const SheetSlot& slot, int strips) {
    const int closed = (slot.flags >> 12) & 1u, rows = (int)X86_MEM32(slot.fx[0] + 0x270u), cols = (int)X86_MEM32(slot.fx[0] + 0x2D0u);
    if (rows < 2 || rows > SHEET_ROWS || cols < 2 || cols > SHEET_COLS) return;
    for (int s = 0; s < strips; s++) {
        uint32_t at = X86_MEM32(slot.fx[s] + 0x184u); if (!at) return;
        for (int c = 0; c < cols; c++) for (int r = 0; r < rows; r++, at += SHEET_POINT) { g_strip[s][c][r].vel = sheet_get(base, at); g_strip[s][c][r].pos = sheet_get(base, at + 0x10u); }
    }
    for (int s = 0; s < strips; s++) {      // a panel's halves share column 0, neighboring panels their last
        int next = s + 1 < strips ? s + 1 : closed ? 0 : -1;
        if (next >= 0) sheet_join(s, next, s & 1 ? cols - 1 : 0, cols, rows);
    }
    const int pairs = strips * (cols - 1), wide = closed ? pairs : pairs + 1;
    for (int s = 0; s < strips; s++) for (int c = 0; c < cols; c++) for (int r = 0; r < rows; r++) g_cloth[(s * (cols - 1) + (s & 1 ? c : cols - 1 - c)) % wide][r] = g_strip[s][c][r];

    SheetShape shape[SHEET_SHAPES]; V3 spine = v3(0.f, 0.f, 0.f);
    const int shapes = sheet_shapes(ctx, base, slot.owner, shape, &spine);
    static V3 out[SHEET_WIDE]; static float gap[SHEET_WIDE];
    if (shapes) {      // each column's way out: from the chest, across the spine, turned toward the piece's own side
        V3 sum = v3(0.f, 0.f, 0.f);
        for (int c = 0; c < wide; c++) { V3 d = sheet_off(shape[0], g_cloth[c][0].pos); out[c] = sheet_unit(vmad(d, -vdot(d, spine), spine)); sum = vmad(sum, 1.f, out[c]); }
        for (int c = 0; c < wide; c++) out[c] = sheet_unit(vmad(out[c], 2.f / (float)wide, sum));
    }
    for (int c = 0; c < pairs; c++) gap[c] = vlen(vsub(g_cloth[(c + 1) % wide][0].pos, g_cloth[c][0].pos));
    const float bottom = X86_MEMF32(slot.fx[0] + 0x24Cu) / (float)cols, drop = X86_MEMF32(slot.fx[0] + 0x174u) / (float)rows;

    for (int r = 1; r < rows; r++) for (int pass = 0; pass < 2; pass++) {
        for (int k = 0; k < 2 * pairs; k++) {      // no column strays from the next, there and back
            int c = k < pairs ? k : 2 * pairs - 1 - k; V3 &a = g_cloth[c][r].pos, &b = g_cloth[(c + 1) % wide][r].pos;
            V3 d = vsub(b, a); float most = 1.25f * (gap[c] + (bottom - gap[c]) * (float)r / (float)(rows - 1)), q = vdot(d, d);
            if (q <= most * most) continue;
            float over = 0.5f * (1.f - most * rsqrt_(q)); a = vmad(a, over, d); b = vmad(b, -over, d);
        }
        for (int c = 0; c < wide; c++) {
            V3 p = g_cloth[c][r].pos, &v = g_cloth[c][r].vel;
            for (int i = 0; i < shapes; i++) {
                V3 d = sheet_off(shape[i], p); float along = vdot(d, out[c]), h = shape[i].r2 - (vdot(d, d) - along * along);
                if (h <= R_TINY) continue;
                h = __builtin_sqrtf(h); if (along >= h || along <= -shape[i].reach) continue;
                p = vmad(p, h - along, out[c]); float in = vdot(v, out[c]); if (in < 0.f) v = vmad(v, -in, out[c]);
            }
            V3 above = g_cloth[c][r - 1].pos, d = vsub(p, above);
            if (r > 1) {      // no row doubles back on the one above
                V3 up = vsub(above, g_cloth[c][r - 2].pos); float uu = vdot(up, up), fold = 0.2f * __builtin_sqrtf(vdot(d, d) * uu) - vdot(d, up);
                if (fold > 0.f) d = vmad(d, fold / (uu + R_TINY), up);
            }
            g_cloth[c][r].pos = vmad(above, drop, sheet_unit(d));
        }
    }

    for (int s = 0; s < strips; s++) {
        uint32_t at = X86_MEM32(slot.fx[s] + 0x184u);
        for (int c = 0; c < cols; c++) for (int r = 0; r < rows; r++, at += SHEET_POINT) { const SheetPoint& p = g_cloth[(s * (cols - 1) + (s & 1 ? c : cols - 1 - c)) % wide][r]; sheet_put(base, at, p.vel); sheet_put(base, at + 0x10u, p.pos); }
    }
}

static void sheet_gather(X86Context& ctx, uint8_t* base, uint32_t fx) {      // hangs the sheet once all of its piece's strips are laid out this frame
    const uint32_t owner = X86_MEM32(fx + 0x90u), flags = X86_MEM32(fx + 0x2CCu);
    const int points = (flags >> 8) & 15u, panels = points + (int)((flags >> 12) & 1u) - 1, first = (flags >> 16) & 0xFFu;
    const int panel = X86_MEM8(fx + 0x59u) - first - points, strips = 2 * panels;
    if (panel < 0 || panel >= panels || strips > SHEET_STRIPS) return;
    const uint32_t bit = 1u << (2 * panel + (X86_MEM8(fx + 0x27Au) - first != panel));
    SheetSlot* s = 0;
    for (int i = 0; i < 8; i++) if (g_sheet[i].owner == owner && g_sheet[i].flags == flags) s = &g_sheet[i];
    for (int i = 0; i < 8 && !s; i++) if (!g_sheet[i].mask || g_sheet[i].frame != g_frame) { s = &g_sheet[i]; s->owner = owner; s->flags = flags; s->mask = 0; }
    if (!s) return;
    if (s->frame != g_frame || (s->mask & bit)) s->mask = 0;
    s->frame = g_frame; s->mask |= bit; s->fx[2 * panel + (X86_MEM8(fx + 0x27Au) - first != panel)] = fx;
    if (s->mask != (1u << strips) - 1u) return;
    s->mask = 0; sheet_hang(ctx, base, *s, strips);
}

static void sheet_start(uint8_t* base, uint32_t fx) {      // the game starts every point at the marker: hang them straight down
    uint32_t at = X86_MEM32(fx + 0x184u); const int rows = (int)X86_MEM32(fx + 0x270u), cols = (int)X86_MEM32(fx + 0x2D0u);
    if (!at) return;
    const float drop = X86_MEMF32(fx + 0x174u) / (float)rows;
    for (int c = 0; c < cols; c++) {
        V3 p = sheet_get(base, at + 0x10u);
        for (int r = 0; r < rows; r++, at += SHEET_POINT, p.z -= drop) { sheet_put(base, at, v3(0.f, 0.f, 0.f)); sheet_put(base, at + 0x10u, p); }
    }
}

X86_FUNC(sub_00229E50) { g_gb = base;
    const uint32_t fx = ctx.ecx, from = X86_MEM32(ctx.esp);
    __imp__sub_00229E50(ctx, base);
    if (!(X86_MEM32(fx + 0x2CCu) & 0x40000000u)) return;
    if (from != SHEET_UPDATE) sheet_start(base, fx);
    else if (X86_MEMF32(DT) != 0.f) sheet_gather(ctx, base, fx);
}
