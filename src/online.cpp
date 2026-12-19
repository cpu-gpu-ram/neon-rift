#include "online.hpp"

#include <atomic>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <mutex>
#include <random>
#include <sstream>
#include <thread>

// platform.hpp pulls in raylib.h, which clashes with windows.h, so only the one function needed is declared here.
std::string dataDir();

#if defined(PLATFORM_ANDROID)
#include <android_native_app_glue.h>
#include <jni.h>
extern "C" struct android_app *GetAndroidApp(void);
#elif defined(_WIN32)
#define WIN32_LEAN_AND_MEAN
#define NOGDI
#define NOUSER
#include <windows.h>
#include <winhttp.h>
#endif

namespace online {

// The board service. HOST and PATH are split for WinHTTP.
static const char *HOST = "jqserahvqwrqwwrhyllv.supabase.co";
static const char *PATH = "/functions/v1/neon-leaderboard";
// Must match GAME_KEY in the edge function. It is in the open source, so it only stops casual hand-made requests.
static const char *GAME_KEY = "neon-rift-board-v1:7f3c9a51d2e84b06";

// ------------------------------------------------------------------ SHA-256 / HMAC
namespace {
struct Sha256 {
    uint32_t h[8] = {0x6a09e667, 0xbb67ae85, 0x3c6ef372, 0xa54ff53a, 0x510e527f, 0x9b05688c, 0x1f83d9ab, 0x5be0cd19};
    uint8_t buf[64];
    size_t len = 0;
    uint64_t bits = 0;
    static uint32_t ror(uint32_t x, int n) { return (x >> n) | (x << (32 - n)); }
    void block(const uint8_t *p) {
        static const uint32_t K[64] = {
            0x428a2f98, 0x71374491, 0xb5c0fbcf, 0xe9b5dba5, 0x3956c25b, 0x59f111f1, 0x923f82a4, 0xab1c5ed5, 0xd807aa98, 0x12835b01,
            0x243185be, 0x550c7dc3, 0x72be5d74, 0x80deb1fe, 0x9bdc06a7, 0xc19bf174, 0xe49b69c1, 0xefbe4786, 0x0fc19dc6, 0x240ca1cc,
            0x2de92c6f, 0x4a7484aa, 0x5cb0a9dc, 0x76f988da, 0x983e5152, 0xa831c66d, 0xb00327c8, 0xbf597fc7, 0xc6e00bf3, 0xd5a79147,
            0x06ca6351, 0x14292967, 0x27b70a85, 0x2e1b2138, 0x4d2c6dfc, 0x53380d13, 0x650a7354, 0x766a0abb, 0x81c2c92e, 0x92722c85,
            0xa2bfe8a1, 0xa81a664b, 0xc24b8b70, 0xc76c51a3, 0xd192e819, 0xd6990624, 0xf40e3585, 0x106aa070, 0x19a4c116, 0x1e376c08,
            0x2748774c, 0x34b0bcb5, 0x391c0cb3, 0x4ed8aa4a, 0x5b9cca4f, 0x682e6ff3, 0x748f82ee, 0x78a5636f, 0x84c87814, 0x8cc70208,
            0x90befffa, 0xa4506ceb, 0xbef9a3f7, 0xc67178f2};
        uint32_t w[64];
        for (int i = 0; i < 16; i++) w[i] = (uint32_t)p[i * 4] << 24 | (uint32_t)p[i * 4 + 1] << 16 | (uint32_t)p[i * 4 + 2] << 8 | p[i * 4 + 3];
        for (int i = 16; i < 64; i++) {
            uint32_t s0 = ror(w[i - 15], 7) ^ ror(w[i - 15], 18) ^ (w[i - 15] >> 3);
            uint32_t s1 = ror(w[i - 2], 17) ^ ror(w[i - 2], 19) ^ (w[i - 2] >> 10);
            w[i] = w[i - 16] + s0 + w[i - 7] + s1;
        }
        uint32_t a = h[0], b = h[1], c = h[2], d = h[3], e = h[4], f = h[5], g = h[6], hh = h[7];
        for (int i = 0; i < 64; i++) {
            uint32_t t1 = hh + (ror(e, 6) ^ ror(e, 11) ^ ror(e, 25)) + ((e & f) ^ (~e & g)) + K[i] + w[i];
            uint32_t t2 = (ror(a, 2) ^ ror(a, 13) ^ ror(a, 22)) + ((a & b) ^ (a & c) ^ (b & c));
            hh = g; g = f; f = e; e = d + t1; d = c; c = b; b = a; a = t1 + t2;
        }
        h[0] += a; h[1] += b; h[2] += c; h[3] += d; h[4] += e; h[5] += f; h[6] += g; h[7] += hh;
    }
    void add(const void *data, size_t n) {
        const uint8_t *p = (const uint8_t *)data;
        bits += (uint64_t)n * 8;
        while (n--) {
            buf[len++] = *p++;
            if (len == 64) { block(buf); len = 0; }
        }
    }
    void done(uint8_t out[32]) {
        uint64_t b = bits;
        uint8_t one = 0x80, zero = 0;
        add(&one, 1);
        while (len != 56) add(&zero, 1);
        uint8_t l[8];
        for (int i = 0; i < 8; i++) l[i] = (uint8_t)(b >> (56 - 8 * i));
        add(l, 8);
        for (int i = 0; i < 8; i++) for (int j = 0; j < 4; j++) out[i * 4 + j] = (uint8_t)(h[i] >> (24 - 8 * j));
    }
};

std::string hexOf(const uint8_t *d, size_t n) {
    static const char *x = "0123456789abcdef";
    std::string s;
    for (size_t i = 0; i < n; i++) { s += x[d[i] >> 4]; s += x[d[i] & 15]; }
    return s;
}

std::string sha256Hex(const std::string &m) {
    Sha256 s; uint8_t o[32];
    s.add(m.data(), m.size()); s.done(o);
    return hexOf(o, 32);
}

std::string hmacHex(const std::string &key, const std::string &msg) {
    uint8_t k[64] = {};
    if (key.size() > 64) { Sha256 s; s.add(key.data(), key.size()); s.done(k); }
    else memcpy(k, key.data(), key.size());
    uint8_t ip[64], op[64];
    for (int i = 0; i < 64; i++) { ip[i] = k[i] ^ 0x36; op[i] = k[i] ^ 0x5c; }
    uint8_t inner[32], out[32];
    Sha256 a; a.add(ip, 64); a.add(msg.data(), msg.size()); a.done(inner);
    Sha256 b; b.add(op, 64); b.add(inner, 32); b.done(out);
    return hexOf(out, 32);
}

// ------------------------------------------------------------------ HTTP, one function per platform
// Returns false when the request couldn't be made at all (no network, timeout). body gets whatever came back.
#if defined(PLATFORM_ANDROID)
// Done in Java (MainActivity.httpRequest), the simplest way to get HTTPS on Android with no extra libraries.
bool http(const std::string &method, const std::string &query, const std::string &json, std::string &body) {
    struct android_app *app = GetAndroidApp();
    if (!app || !app->activity || !app->activity->vm) return false;
    JavaVM *vm = app->activity->vm;
    JNIEnv *env = nullptr;
    if (vm->AttachCurrentThread(&env, nullptr) != JNI_OK || !env) return false;
    bool ok = false;
    jclass cls = env->GetObjectClass(app->activity->clazz);
    jmethodID m = cls ? env->GetMethodID(cls, "httpRequest", "(Ljava/lang/String;Ljava/lang/String;Ljava/lang/String;)Ljava/lang/String;") : nullptr;
    if (m) {
        std::string url = std::string("https://") + HOST + PATH + query;
        jstring jm = env->NewStringUTF(method.c_str()), ju = env->NewStringUTF(url.c_str()), jb = env->NewStringUTF(json.c_str());
        jstring r = (jstring)env->CallObjectMethod(app->activity->clazz, m, jm, ju, jb);
        if (env->ExceptionCheck()) env->ExceptionClear();
        else if (r) {
            const char *c = env->GetStringUTFChars(r, nullptr);
            if (c) { body = c; ok = true; env->ReleaseStringUTFChars(r, c); }
            env->DeleteLocalRef(r);
        }
        env->DeleteLocalRef(jm); env->DeleteLocalRef(ju); env->DeleteLocalRef(jb);
    } else if (env->ExceptionCheck()) env->ExceptionClear();
    if (cls) env->DeleteLocalRef(cls);
    vm->DetachCurrentThread();
    return ok;
}
#elif defined(_WIN32)
// WinHTTP comes with Windows: no console window flashing up, nothing extra to ship.
bool http(const std::string &method, const std::string &query, const std::string &json, std::string &body) {
    auto wide = [](const std::string &s) { return std::wstring(s.begin(), s.end()); };
    bool ok = false;
    HINTERNET ses = WinHttpOpen(L"NeonRift", WINHTTP_ACCESS_TYPE_DEFAULT_PROXY, WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0);
    if (!ses) return false;
    WinHttpSetTimeouts(ses, 8000, 8000, 10000, 10000);
    HINTERNET con = WinHttpConnect(ses, wide(HOST).c_str(), INTERNET_DEFAULT_HTTPS_PORT, 0);
    HINTERNET req = con ? WinHttpOpenRequest(con, wide(method).c_str(), wide(std::string(PATH) + query).c_str(), nullptr,
                                             WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES, WINHTTP_FLAG_SECURE) : nullptr;
    if (req) {
        const wchar_t *hdr = L"Content-Type: application/json\r\n";
        if (WinHttpSendRequest(req, hdr, (DWORD)-1L, (LPVOID)json.data(), (DWORD)json.size(), (DWORD)json.size(), 0) &&
            WinHttpReceiveResponse(req, nullptr)) {
            ok = true;
            DWORD n = 0;
            while (WinHttpQueryDataAvailable(req, &n) && n > 0) {
                std::string chunk(n, '\0');
                DWORD got = 0;
                if (!WinHttpReadData(req, &chunk[0], n, &got)) break;
                body.append(chunk.data(), got);
            }
        }
        WinHttpCloseHandle(req);
    }
    if (con) WinHttpCloseHandle(con);
    WinHttpCloseHandle(ses);
    return ok;
}
#else
// Linux desktop: the curl command line tool, which nearly every distro has. No curl, no board; the game is fine.
bool http(const std::string &method, const std::string &query, const std::string &json, std::string &body) {
    static std::atomic<int> seq{0};
    std::string cmd = "curl -s -m 10 ";
    std::string tmp;
    if (method == "POST") {
        tmp = dataDir() + "neon_rift_upload_" + std::to_string(seq++) + ".json";
        FILE *f = fopen(tmp.c_str(), "wb");
        if (!f) return false;
        fwrite(json.data(), 1, json.size(), f);
        fclose(f);
        std::string q;  // single-quote the path for the shell
        for (char c : tmp) { if (c == '\'') q += "'\\''"; else q += c; }
        cmd += "-X POST -H 'Content-Type: application/json' --data-binary @'" + q + "' ";
    }
    cmd += std::string("'https://") + HOST + PATH + query + "' 2>/dev/null";
    FILE *p = popen(cmd.c_str(), "r");
    bool ok = false;
    if (p) {
        char b[4096];
        size_t n;
        while ((n = fread(b, 1, sizeof b, p)) > 0) body.append(b, n);
        ok = pclose(p) == 0;
    }
    if (!tmp.empty()) remove(tmp.c_str());
    return ok;
}
#endif

// ------------------------------------------------------------------ shared state
std::mutex mu;
Status gBoard = ST_IDLE, gSubmit = ST_IDLE;
std::vector<Entry> gEntries;
int gRank = 0;
std::string gReason;

std::string jsonStr(const std::string &s) {
    std::string o = "\"";
    for (unsigned char c : s) {
        if (c == '"' || c == '\\') { o += '\\'; o += (char)c; }
        else if (c >= 0x20 && c < 0x7f) o += (char)c;
    }
    return o + "\"";
}
}  // namespace

// ------------------------------------------------------------------ public
static void submitClean(const std::string &name, const Run &r);

void refresh() {
    {
        std::lock_guard<std::mutex> l(mu);
        if (gBoard == ST_LOADING) return;
        gBoard = ST_LOADING;
    }
    std::thread([] {
        std::string body;
        bool ok = http("GET", "?format=txt&limit=10", "", body);
        std::vector<Entry> rows;
        if (ok) {
            std::istringstream ss(body);
            std::string line;
            while (std::getline(ss, line)) {
                std::vector<std::string> f;
                std::string cell;
                std::istringstream ls(line);
                while (std::getline(ls, cell, '\t')) f.push_back(cell);
                if (f.size() < 5) continue;
                Entry e;
                e.name = f[0]; e.score = atoll(f[1].c_str()); e.wave = atoi(f[2].c_str()); e.difficulty = f[3]; e.ship = f[4];
                rows.push_back(e);
            }
            // a reply that isn't the board (an error page, a captive portal) counts as offline
            if (rows.empty() && !body.empty()) ok = false;
        }
        std::lock_guard<std::mutex> l(mu);
        gBoard = ok ? ST_OK : ST_OFFLINE;
        if (ok) gEntries = rows;
    }).detach();
}

void submit(const Run &r) {
    std::string name = cleanName(r.name);
    if (name.empty()) return;
    {
        std::lock_guard<std::mutex> l(mu);
        gSubmit = ST_LOADING; gRank = 0; gReason.clear();
    }
    // the server signs what it stores: printable ASCII, cut to its column sizes
    auto field = [](const std::string &v, size_t n) {
        std::string o;
        for (unsigned char c : v) if (c >= 0x20 && c < 0x7f && c != '"' && c != '\\') o += (char)c;
        return o.substr(0, n);
    };
    Run r2 = r;
    r2.difficulty = field(r.difficulty, 24); r2.ship = field(r.ship, 24); r2.platform = field(r.platform, 12); r2.version = field(r.version, 12);
    submitClean(name, r2);
}

static void submitClean(const std::string &name, const Run &r) {
    std::string sig = hmacHex(GAME_KEY, name + "|" + std::to_string(r.score) + "|" + std::to_string(r.wave) + "|" + r.difficulty + "|" + r.ship
                                            + "|" + std::to_string(r.seconds) + "|" + r.platform + "|" + r.version);
    std::string json = "{\"name\":" + jsonStr(name) + ",\"score\":" + std::to_string(r.score) + ",\"wave\":" + std::to_string(r.wave)
                       + ",\"difficulty\":" + jsonStr(r.difficulty) + ",\"ship\":" + jsonStr(r.ship) + ",\"seconds\":" + std::to_string(r.seconds)
                       + ",\"platform\":" + jsonStr(r.platform) + ",\"version\":" + jsonStr(r.version) + ",\"sig\":\"" + sig + "\"}";
    std::thread([json] {
        std::string body;
        bool ok = http("POST", "", json, body);
        int rank = 0;
        std::string reason;
        bool accepted = ok && body.find("\"ok\":true") != std::string::npos;
        if (accepted) {
            size_t p = body.find("\"rank\":");
            if (p != std::string::npos) rank = atoi(body.c_str() + p + 7);
        } else if (ok) {
            size_t p = body.find("\"reason\":\"");
            if (p != std::string::npos) reason = body.substr(p + 10, body.find('"', p + 10) - (p + 10));
            else reason = "refused";
        }
        {
            std::lock_guard<std::mutex> l(mu);
            gSubmit = accepted ? ST_OK : ST_OFFLINE;
            gRank = rank;
            gReason = reason;
        }
        if (accepted) refresh();
    }).detach();
}

Status boardStatus() { std::lock_guard<std::mutex> l(mu); return gBoard; }
std::vector<Entry> board() { std::lock_guard<std::mutex> l(mu); return gEntries; }
Status submitStatus() { std::lock_guard<std::mutex> l(mu); return gSubmit; }
int lastRank() { std::lock_guard<std::mutex> l(mu); return gRank; }
std::string lastReason() { std::lock_guard<std::mutex> l(mu); return gReason; }

std::string cleanName(const std::string &s) {
    std::string o;
    for (char c : s) {
        if (c >= 'a' && c <= 'z') c = (char)(c - 32);
        if ((c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || (c == ' ' && !o.empty() && o.back() != ' ')) o += c;
    }
    while (!o.empty() && o.back() == ' ') o.pop_back();
    if (o.size() > 14) o.resize(14);
    while (!o.empty() && o.back() == ' ') o.pop_back();
    return o.size() >= 3 ? o : "";
}

std::string randomPilotName() {
    static const char *A[] = {"NEON", "VOID", "RIFT", "PULSE", "NOVA", "LASER", "GHOST", "IRON", "SOLAR", "ION", "HYPER", "STATIC"};
    static const char *N[] = {"FOX", "WOLF", "HAWK", "VIPER", "COMET", "BLADE", "RAVEN", "LYNX", "SHARK", "DRAKE", "ORBIT", "SPARK"};
    std::mt19937 rng((unsigned)time(nullptr) ^ (unsigned)(uintptr_t)&rng);
    return std::string(A[rng() % 12]) + " " + N[rng() % 12] + " " + std::to_string(10 + rng() % 90);
}

bool selfTest() {
    // FIPS 180-2 and RFC 4231 test vectors
    bool a = sha256Hex("abc") == "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad";
    bool b = sha256Hex("") == "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855";
    bool c = hmacHex("Jefe", "what do ya want for nothing?") == "5bdcc146bf60754e6a042426089575c75a003f089d2739839dec58b964ec3843";
    bool d = sha256Hex("abcdbcdecdefdefgefghfghighijhijkijkljklmklmnlmnomnopnopq") == "248d6a61d20638b8e5c026930c3e6039a33ce45964ff2167f6ecedd419db06c1";
    printf("online self-test: sha256(abc) %s, sha256(empty) %s, hmac rfc4231 #2 %s, sha256(two blocks) %s\n", a ? "ok" : "FAIL", b ? "ok" : "FAIL",
           c ? "ok" : "FAIL", d ? "ok" : "FAIL");
    printf("online self-test: name cleaning \"%s\" \"%s\" \"%s\"\n", cleanName("  neon   fox!! 42 ").c_str(), cleanName("ab").c_str(),
           cleanName("averyveryverylongpilotname").c_str());
    return a && b && c && d && cleanName("  neon   fox!! 42 ") == "NEON FOX 42" && cleanName("ab").empty();
}

}  // namespace online
