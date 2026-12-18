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
__declspec(dllimport) unsigned long long __stdcall VirtualQuery(const void*, void*, unsigned long long);
uint32_t R_NORM = 0x480F80u, R_ALT = 0x481510u, R_ORD = 0x481AA0u, R_T = 20u, R_N18 = 18u;
uint32_t S_TBL = 0x481AF0u, S_N = 7u;
int roster_ready = 0;
}
X86_EXTERN_FUNC(sub_00318BF0);  // CRT malloc(size)
X86_EXTERN_FUNC(__imp__sub_000F2F90);
X86_EXTERN_FUNC(__imp__sub_0020CA00);
X86_EXTERN_FUNC(__imp__sub_000DB6E0);  // the human input's update: this(ecx) = human input
X86_EXTERN_FUNC(__imp__sub_00030BC0);  // the damage an actor takes from a hit type: this(ecx) = actor, (u8 type), result in st0
X86_EXTERN_FUNC(__imp__sub_0020A210);  // a model's draw: this(ecx) = model, (matrix*, flag)
X86_EXTERN_FUNC(__imp__sub_0020F7D0);
X86_EXTERN_FUNC(__imp__sub_0009F910);  // play a motion: this(ecx) = actor, (motion, 0 one-shot / 1 loop, ...) ret 0x18; GameCube fn_80097CE8
X86_EXTERN_FUNC(__imp__sub_000B2F70);
X86_EXTERN_FUNC(__imp__sub_000BFB40);  // a controller's animation event: this(ecx) = controller, (from, event, value, value2) ret 0x10; GameCube fn_800CDF84
X86_EXTERN_FUNC(__imp__sub_00030B00);  // stop an actor's one-shot: this(ecx) = actor, (x) ret 4; GameCube fn_8009AEC8
X86_EXTERN_FUNC(__imp__sub_00045A60);  // add to an actor's rage: this(ecx) = actor, (f32) ret 4; GameCube fn_80086A2C
X86_EXTERN_FUNC(sub_000CCD90);
X86_EXTERN_FUNC(sub_00096A40);  // is an action held: this(ecx) = controller, (action) ret 4; GameCube fn_800CC148  // a controller launches its picked projectile: this(ecx) = controller, (a, b, c, d) ret 0x10; GameCube fn_800F0C70  // was an action pressed: this(ecx) = controller, (action) ret 4; GameCube fn_800CC0BC  // a model's pose: this(ecx) = model, (matrices*, flag); GameCube fn_8019D5E0
X86_EXTERN_FUNC(__imp__sub_00278050);  // the game clock's frame update: this(ecx) = the clock (0x49E8E0)
X86_EXTERN_FUNC(__imp__sub_00063EB0);  // an entity's logic pass: this(ecx) = entity
X86_EXTERN_FUNC(__imp__sub_000640B0);  // an entity's pose pass: this(ecx) = entity
X86_EXTERN_FUNC(__imp__sub_002CEC40);
X86_EXTERN_FUNC(__imp__sub_000AB770);  // an entity from its handle (cdecl)
X86_EXTERN_FUNC(__imp__sub_0008D5D0);  // the AI enemy choice's skip test (cdecl brain actor, candidate): 1 = not an enemy
X86_EXTERN_FUNC(__imp__sub_0006FC40);  // the actor's target (thiscall actor): the brain's, else [actor+0x19C]
X86_EXTERN_FUNC(__imp__sub_00209FA0);
X86_EXTERN_FUNC(__imp__sub_000AE770);  // a model's fade: this(ecx) = model, (alpha, seconds)  // the Havok world's step: this(ecx) = world, (float seconds)

static const uint32_t NORM = 0x480F80u, ALT = 0x481510u, ORD = 0x481AA0u, REC = 0x47u;
static const int MAX_NEW = 27;   // the 15 x 3 select grid: 18 originals + 27
static char g_dir[600];
static char g_log[262144];
static uint32_t g_logn = 0;

static uint32_t slen(const char* s) { uint32_t n = 0; while (s[n]) n++; return n; }
static void logs(const char* s) { while (*s && g_logn < sizeof(g_log) - 1) g_log[g_logn++] = *s++; }
static void logn(uint32_t v) { char b[12]; int i = 11; b[i] = 0; do { b[--i] = (char)('0' + v % 10); v /= 10; } while (v); logs(b + i); }
static void path(char* out, const char* rel) { uint32_t n = slen(g_dir); for (uint32_t i = 0; i < n; i++) out[i] = g_dir[i]; uint32_t j = 0; while (rel[j]) { out[n + j] = rel[j]; j++; } out[n + j] = 0; }
static int write_to(const char* p) {
    void* h = CreateFileA(p, 0x40000000u /*GENERIC_WRITE*/, 3, 0, 2 /*CREATE_ALWAYS*/, 0x80, 0);
    if (h == (void*)~(uintptr_t)0) return 0;
    uint32_t w; WriteFile(h, g_log, g_logn, &w, 0); CloseHandle(h); return 1;
}
static void flush_log() {
    char p[700];
    if (g_dir[0]) { path(p, "logs\\roster.log"); if (write_to(p)) return; logs("[logs folder failed, error "); logn(GetLastError()); logs("]\r\n"); path(p, "roster.log"); if (write_to(p)) return; }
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
static Stage g_st[S_ADD];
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
struct SelChar { uint32_t color, voice; };
static SelChar g_sel[MAX_NEW];
__attribute__((noinline)) static void sel_character(const char* internal, SelChar& c) {
    char rel[120] = "mods\\characters\\", p[700]; sel_cat(rel, internal, 100); sel_cat(rel, ".character", 120);
    c.color = 0xFFFFFFu; c.voice = 0;
    path(p, rel); uint32_t n = read_file(p, g_fa, 65536); if (n == ~0u) return;
    for (uint32_t i = 0; i < n;) {
        uint32_t e = i; while (e < n && g_fa[e] != '\n') e++;
        uint32_t le = e; if (le > i && g_fa[le - 1] == '\r') le--;
        char w1[64], w2[64], rest[64]; words((const char*)g_fa + i, le - i, w1, w2, rest);
        if (s_ieq(w1, "COLOR")) c.color = sel_uint(w2) & 0xFFFFFFu;
        else if (s_ieq(w1, "VOICE")) c.voice = sel_uint(w2);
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
__attribute__((noinline)) static void select_init(const Entry* e, int count_) {
    uint32_t count = count_ < 0 ? 0u : (uint32_t)count_; if (count > SEL_SLOTS - SEL_NEW) count = SEL_SLOTS - SEL_NEW;
    char p[700]; path(p, "turlin_backup\\select\\main.big");
    if (GetFileAttributesA(p) == 0xFFFFFFFFu) { logs("select screen: no templates in turlin_backup\\select (run the Turlin Engine installer): the menus are left as they are\r\n"); return; }
    for (uint32_t i = 0; i < count; i++) sel_character(e[i].internal, g_sel[i]);
    sel_movie("turlin_backup\\select\\main.big", "mods\\Apt\\clash\\main.big", 0, e, count);
    sel_movie("turlin_backup\\select\\mainBE.big", "mods\\Apt\\clash\\mainBE.big", 0, e, count);
    sel_movie("turlin_backup\\select\\charselect.big", "mods\\Apt\\clash\\screens\\clashCharSelect.big", 1, e, count);
    sel_tiles(e, count);
    sel_portraits(e, count);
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
struct Piece { char internal[32], name[32], stats[32], alt[32], z[200]; int hasZ, ret, air; float drop; char list[4][64]; uint32_t nlist, fx_add, fx_base; };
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
    c.name[0] = c.stats[0] = c.alt[0] = c.z[0] = 0; c.hasZ = c.ret = c.air = 0; c.drop = 0.f; c.nlist = 0; c.fx_add = c.fx_base = 0;
    for (uint32_t i = 0; i < n;) {
        uint32_t e = i; while (e < n && g_fa[e] != '\n') e++;
        uint32_t le = e; if (le > i && g_fa[le - 1] == '\r') le--;
        const char* l = (const char*)g_fa + i; char w1[64], w2[64], rest[64]; words(l, le - i, w1, w2, rest);
        if (s_ieq(w1, "NAME")) scpy(c.name, rest, 32);
        else if (s_ieq(w1, "STATS")) scpy(c.stats, w2, 32);
        else if (s_ieq(w1, "ALTSTATS")) scpy(c.alt, w2, 32);
        else if (s_ieq(w1, "LIST")) { if (c.nlist < 4) scpy(c.list[c.nlist++], rest, 64); }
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
__attribute__((noinline)) static void pc_append(uint32_t count, const char* stock, const char* tail, const char* dst, const char* what) {
    char p[700]; path(p, stock);
    uint32_t n = read_file(p, g_fo, FBUF / 2), any = 0;
    if (n == ~0u) { logs("characters: no "); logs(stock); logs(" (run the Turlin Engine installer): "); logs(what); logs(" not joined\r\n"); return; }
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
    pc_write("mods\\Misc\\Global.not", g_fo, w, T > 0, "Global.not");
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
    pc_templates(g_npc);
    pc_append(g_npc, "turlin_backup\\stock\\game.nfx", ".nfx", "mods\\Misc\\game.nfx", "game.nfx");
    pc_append(g_npc, "turlin_backup\\stock\\nvblist.txt", 0, "mods\\Misc\\nvblist.txt", "nvblist.txt");
    static const char* LANG[4] = { "ENG", "FRA", "GER", "ITA" };
    for (int k = 0; k < 4; k++) pc_hud(g_npc, LANG[k]);
    // 4. the effect cache
    uint32_t base_use = 0, add = 0;
    for (uint32_t i = 0; i < g_npc; i++) { add += g_pc[i].fx_add; if (g_pc[i].fx_base > base_use) base_use = g_pc[i].fx_base; }
    uint32_t need = add ? ((base_use + add + 0x800u + 0x3FFu) & ~0x3FFu) : 0;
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
// sub_000DD230(name) loads a template file (Misc\<name>.NOT; "NOT\x10" magic, version 1): "global" at boot, from sub_000DD550,
// is the first shared file the game opens. (sub_00065AA0 is NOT it: that one reads <name>.nhc.)
X86_EXTERN_FUNC(__imp__sub_000DD230);
X86_FUNC(sub_000DD230) { turlin_boot(); __imp__sub_000DD230(ctx, base); }
// ---- end of the self-contained characters ----
// ---- stage materials ----
// The game's materials are text definitions (Materials\Shaders\*.nsa: name { shader masked|alpha|glass|add|... texture ... }), read once
// at boot by sub_001D7AB0 as four fixed files (shaders, editor, constraints, definitions) through sub_001D6CB0(name, 0x63).
// A world material with no definition draws as a plain opaque texture. Stage packs bring their own definitions as
// mods\Stages\*.nsa; they are joined into mods\Materials\Shaders\turlin.nsa here, just before the game reads its materials, and
// that file is loaded as a fifth one (nothing of the game's or ImperfectLab's shaders.nsa is touched).
X86_EXTERN_FUNC(__imp__sub_001D7AB0);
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
        for (uint32_t k = 0; k < m; k++) g_fb[n++] = g_fa[k];
        g_fb[n++] = '\r'; g_fb[n++] = '\n';
        logs("materials: "); logs(names[i]); logs("\r\n");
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
    }
}
void roster_init(X86Context& ctx, uint8_t* base) {
    roster_ready = 1;
    turlin_boot();
    logs("roster extension v50 (self-contained characters joined at start; select screens filled at start; see-through Z; baton return; air throw; shield throw; gliding; cloth hidden under Z; stage materials; stage slots read at start; everything unlocked; near plane 0.5 m on big levels; portals pass; culling 500 m)\r\n");
    z_init(ctx, base);
    gun_init();
    laser_init();
    shield_init();
    health_init();
    imp_init();
    stage_init(ctx, base);
    Entry* e = g_e;
    int count = read_roster(e);
    g_count = count;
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
    g_zmem = guest_malloc(ctx, base, 256u);
    if (g_zmem) g_zmem = (g_zmem + 15u) & ~15u;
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
X86_FUNC(sub_000DB6E0) { g_gb = base;
    uint32_t input = ctx.ecx, owner = X86_MEM32(input + 0x5C4u);
    own(ctx, base, owner ? X86_MEM32(owner + 0xF4u) : 0, __imp__sub_000DB6E0);
    if (g_zn) { z_update(ctx, base, input); imp_frame(ctx, base, input); }
}
X86_FUNC(sub_00063EB0) { g_gb = base; uint32_t e = ctx.ecx; own(ctx, base, e, __imp__sub_00063EB0); laser_tick(ctx, base, e); }
X86_FUNC(sub_000640B0) { g_gb = base; own(ctx, base, ctx.ecx, __imp__sub_000640B0); }

// The clock's update (GameCube z_time on fn_801AF790): its time scale (+0x58, easing toward +0x60) times `now` for the frame; `now`
// eases toward the slowest live Bullet Time's world speed at 4 a second of real time (+0x30).
X86_FUNC(sub_00278050) { g_gb = base;
    uint32_t c = ctx.ecx;
    float target = 1.f;
    if (g_zn) for (int i = 0; i < 2; i++) { ZSlot* s = z_live(ctx, base, g_slot[i].actor, 64); if (s && g_z[s->entry].slow < target) target = g_z[s->entry].slow; }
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
// v48: Havok steps at most 1/20 s, so a stall isn't resolved as one big push
static const float STEP_MAX = 0.05f;
X86_FUNC(sub_002CEC40) { g_gb = base;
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
struct GunState { uint32_t actor, last; int entry; float progress; uint32_t attack, shot, ctrl; };
static GunState g_gs[4]; static int g_gs_next = 0;
static uint32_t g_draw_actor = 0;
static int g_gun_logged = 0;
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
    }
}
static float gf(int e, int o) { float v; uint8_t* p = &g_gun[e][o]; __builtin_memcpy(&v, p, 4); return v; }
// The gun entry of an actor: its entity name ("plr_<internal>" / "plr_alt<Internal>") matches an entry's, or -1.
static int gun_entry(uint8_t* base, uint32_t actor) {
    for (uint32_t o = 0; o < 0x800u; o += 4) {
        if (X86_MEM8(actor + o) != 'p' || X86_MEM8(actor + o + 1) != 'l' || X86_MEM8(actor + o + 2) != 'r' || X86_MEM8(actor + o + 3) != '_') continue;
        char t[40]; int n = 0;
        for (; n < 32; n++) { t[n] = (char)X86_MEM8(actor + o + (uint32_t)n); if (!t[n]) break; }
        t[31] = 0;
        for (int e = 0; e < g_gunn; e++) if (ieq(t, (const char*)&g_gun[e][0xA0]) || ieq(t, (const char*)&g_gun[e][0xC0])) return e;
        return -1;
    }
    return -1;
}
static GunState* gun_state(uint8_t* base, uint32_t actor) {
    for (int i = 0; i < 4; i++) if (g_gs[i].actor == actor) return g_gs[i].entry >= 0 ? &g_gs[i] : 0;
    GunState& s = g_gs[g_gs_next++ & 3];
    s.actor = actor; s.entry = gun_entry(base, actor); s.progress = 0.f; s.last = 0; s.attack = 0; s.shot = 0; s.ctrl = 0;
    if (s.entry >= 0 && g_gun_logged < 4) { g_gun_logged++; logs("gun: actor "); logn(actor); logs(" has the gun of "); logs((const char*)&g_gun[s.entry][0xA0]); logs("\r\n"); flush_log(); }
    return s.entry >= 0 ? &s : 0;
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
static int g_drawn_logged = 0;
static void gun_pose(X86Context& ctx, uint8_t* base, uint32_t model, uint32_t actor) {
    GunState* s = gun_state(base, actor);
    if (!s) return;
    int e = s->entry;
    uint32_t data = X86_MEM32(model), mats = X86_MEM32(model + 0x64u), pos = X86_MEM32(model + 0xB0u);
    if (!gptr(data) || !gptr(mats) || !gptr(pos) || X86_MEM8(data + 9u) < g_gun[e][3]) return;
    uint32_t now = X86_MEM32(CLOCK), dt = s->last ? now - s->last : 0;
    if (dt > 100u) dt = 100u;
    s->last = now;
    int on = g_zn ? z_live(ctx, base, actor, 128) != 0 : 0;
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
    if (s->progress < 1.f || energy(ctx, base, actor) < cost) { ctx.eax = 0xFFFFFFFFu; ctx.esp += 4u + 0x18u; return; }   // nothing plays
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
static const uint32_t SHOT_RUN = 0x150u, SHOT_WALK = 0x151u, ST_STAND = 2u, ST_WALK = 3u, ST_RUN = 4u;
static const uint32_t PICK = 0x429u, PICK2 = 0x42Au, MUZZLE_AT = 0x42Bu, MUZZLE_KIND_AT = 0x42Cu, MAGIC_COST = 0x434u;
static GunState* gun_known(uint32_t actor) { for (int i = 0; i < 4; i++) if (g_gs[i].actor == actor && g_gs[i].entry >= 0) return &g_gs[i]; return 0; }
// the real motion is a ground shot (standing, walking or running) and still playing
static int ground_shot(uint8_t* base, uint32_t actor) {
    uint32_t a = anim_of(base, actor);
    if (!gptr(a) || !X86_MEM32(a + 0x48u)) return 0;
    uint32_t m = X86_MEM32(a + 0x44u);
    return m == SHOT_GROUND || m == SHOT_RUN || m == SHOT_WALK;
}
static int any_shot(uint8_t* base, GunState* s) { return ground_shot(base, s->actor) || shooting(base, s) || (anim_of(base, s->actor) && X86_MEM32(anim_of(base, s->actor) + 0x44u) == SHOT_AIR && X86_MEM32(anim_of(base, s->actor) + 0x48u)); }
static int in_move_state(uint8_t* base, uint32_t ctrl) { uint8_t st = X86_MEM8(ctrl + 0x18u); return st >= ST_STAND && st <= ST_RUN; }
// drawn and the shot's energy taken (GameCube charge)
static int charge(X86Context& ctx, uint8_t* base, GunState* s) {
    float cost = gf(s->entry, 8);
    if (s->progress < 1.f || energy(ctx, base, s->actor) < cost) return 0;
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
static int g_move_logged = 0, g_event_logged = 0;
// GameCube gun_pressed: while the gun is drawn the ranged attack (1) is never pressed and attack (2) isn't during a shot. In Stand,
// Walk and Run an attack plays the shot here (the arm aimed over the stand, walk or run) and answers no, so the actor moves on.
X86_FUNC(sub_000B2F70) { g_gb = base;
    uint32_t ctrl = ctx.ecx, action = X86_MEM32(ctx.esp + 4u), actor = X86_MEM32(ctrl + 0xF4u);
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
// GameCube gun_event: Stand, Walk and Run drop a bullet event (0x04), so during a ground shot the bullet launches here from the
// muzzle at the opponent (pick 86, the muzzle attachment 3 of kind 0x15), as the attack states would.
X86_FUNC(sub_000BFB40) { g_gb = base;
    uint32_t ctrl = ctx.ecx, ev = X86_MEM32(ctx.esp + 8u), actor;
    if (g_gunn && ev == 4u && in_move_state(base, ctrl) && gptr(actor = X86_MEM32(ctrl + 0xF4u)) && gun_known(actor) && ground_shot(base, actor)) {
        X86_MEM8(ctrl + PICK) = 86; X86_MEM8(ctrl + PICK2) = 0; X86_MEMF32(ctrl + MAGIC_COST) = 0.f;
        X86_MEM8(ctrl + MUZZLE_AT) = 3; X86_MEM8(ctrl + MUZZLE_KIND_AT) = 0x15;
        X86Context saved = ctx;
        X86_PUSH32(0u); X86_PUSH32(1u); X86_PUSH32(0u); X86_PUSH32(0u); X86_PUSH32(0u);
        ctx.ecx = ctrl;
        sub_000CCD90(ctx, base);
        ctx = saved;
        if (g_event_logged < 6) { g_event_logged++; logs("gun: bullet on the move\r\n"); flush_log(); }
        ctx.eax = 1; ctx.esp += 4u + 0x10u; return;
    }
    __imp__sub_000BFB40(ctx, base);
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
X86_FUNC(sub_0020F7D0) { g_gb = base;
    uint32_t model = ctx.ecx, actor = g_draw_actor;
    __imp__sub_0020F7D0(ctx, base);
    if (g_gunn && actor && gptr(actor) && X86_MEM32(actor + 0x1CCu) == model) gun_pose(ctx, base, model, actor);
    if (g_shn && actor && gptr(actor) && X86_MEM32(actor + 0x1CCu) == model) shield_pose(base, model, actor);
}

static int g_held_logged = 0;
// A model's draw with an actor's world matrix (actor + 0x90): drawn at the actor's Z size (GameCube z_pose).
X86_FUNC(sub_0020A210) { g_gb = base;
    uint32_t m = X86_MEM32(ctx.esp + 4u);
    g_draw_actor = m >= 0x90u ? m - 0x90u : 0;
    if (g_zn && g_zmem && m) {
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
static uint32_t gcall(X86Context& ctx, uint8_t* base, X86Func* fn, uint32_t target, uint32_t self, const uint32_t* a, int n, float* f = 0) {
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
static uint32_t g_view;   // v37: the camera view, captured from the portal walk's argument (0x4B4080 is 0 at draw time on the port)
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
            if (cull) { ctx.eax = 0; ctx.esp += 4u; return; }
        }
    }
    __imp__sub_001CE690(ctx, base);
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
    { uint32_t v = X86_MEM32(ctx.esp + 4u); if (gptr(v)) { g_view = v; if (g_cron) near_fix(base, v); } }
    // v37: back on (with every sector visible, the batch culling below has to work: it now gets the view from here)
    if (g_cron) { ctx.eax = 1; ctx.esp += 8u; return; }
    __imp__sub_000AA820(ctx, base);
}
X86_FUNC(sub_000A9FF0) { g_gb = base;
    cull_scan(base);
    { uint32_t v = X86_MEM32(ctx.esp + 4u); if (gptr(v)) g_view = v; }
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
static uint32_t sh_name(int e, uint32_t o) { return g_shmem + 0x40u + SH_ENTRY * (uint32_t)e + o; }   // a name in guest memory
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
        uint32_t a[3] = { sh_name(e, 0x80), 0x15u, g_sh[e][0xA3] };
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
    for (int j = 0; j < 2; j++) if (!g_shtpl[e][j]) { uint32_t a[2] = { sh_name(e, 0x40u + 0x20u * (uint32_t)j), 0u }; g_shtpl[e][j] = gcall(ctx, base, sub_000DCFC0, 0, 0, a, 2); }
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
    __imp__sub_000A4930(ctx, base);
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
