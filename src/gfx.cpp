#include "gfx.hpp"

#include "platform.hpp"

Font gFont, gFontBig;
bool gFontOwned = false;
float gTextScale = 1;

void loadFont() {
    std::vector<std::string> cands = {assetPath("fonts/NotoSans-Bold.ttf")};
    if (!isAndroid())
        for (const char *c : {"/usr/share/fonts/noto/NotoSans-Bold.ttf", "/usr/share/fonts/TTF/DejaVuSans-Bold.ttf",
                              "/usr/share/fonts/liberation/LiberationSans-Bold.ttf", "/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf"})
            cands.push_back(c);
    for (const std::string &c : cands) {
        if (!isAndroid() && !FileExists(c.c_str())) continue;  // Android assets live inside the APK, FileExists can't see them
        Font f = LoadFontEx(c.c_str(), 48, nullptr, 0);
        if (f.glyphCount > 0 && f.texture.id != 0) {
            gFont = f;
            gFontBig = LoadFontEx(c.c_str(), 160, nullptr, 0);
            if (gFontBig.glyphCount == 0) gFontBig = gFont;
            gFontOwned = true;
            for (Font *ft : {&gFont, &gFontBig}) {
                GenTextureMipmaps(&ft->texture);
                SetTextureFilter(ft->texture, TEXTURE_FILTER_BILINEAR);  // with mipmaps: sharp, no trilinear blur
            }
            return;
        }
    }
    gFont = gFontBig = GetFontDefault();
}

void unloadFont() {
    if (!gFontOwned) return;
    if (gFontBig.texture.id != gFont.texture.id) UnloadFont(gFontBig);
    UnloadFont(gFont);
    gFontOwned = false;
}

// align: 0 left, 1 centre, 2 right
void text(const std::string &s, float x, float y, float size, Color c, int align) {
    float sp = size * 0.04f;
    const Font &f = size * gTextScale > 44 ? gFontBig : gFont;  // the small atlas is 48 px: use it only when shrinking
    Vector2 m = MeasureTextEx(f, s.c_str(), size, sp);
    if (align == 1) x -= m.x / 2;
    if (align == 2) x -= m.x;
    DrawTextEx(f, s.c_str(), V(x, y), size, sp, c);
}

// --------------------------------------------------------------- drawing ---
void neonLine(Vector2 a, Vector2 b, Color c, float w) {
    DrawLineEx(a, b, w * 3.2f, fadeC(c, c.a / 255.f * 0.16f));
    DrawLineEx(a, b, w, c);
}
void neonShape(Vector2 c, const Vector2 *pts, int n, float ang, float sc, Color col, float w) {
    Vector2 t[24];
    float cs = cosf(ang), sn = sinf(ang);
    for (int i = 0; i < n; i++)
        t[i] = V(c.x + (pts[i].x * cs - pts[i].y * sn) * sc, c.y + (pts[i].x * sn + pts[i].y * cs) * sc);
    Color glow = fadeC(col, col.a / 255.f * 0.16f);
    for (int i = 0; i < n; i++) DrawLineEx(t[i], t[(i + 1) % n], w * 3.4f, glow);
    for (int i = 0; i < n; i++) DrawLineEx(t[i], t[(i + 1) % n], w, col);
    for (int i = 0; i < n; i++) DrawCircleV(t[i], w * 0.5f, col);
}
void neonCircle(Vector2 c, float r, Color col, float w) {
    DrawRing(c, r - w * 1.6f, r + w * 1.6f, 0, 360, 48, fadeC(col, col.a / 255.f * 0.16f));
    DrawRing(c, r - w * 0.5f, r + w * 0.5f, 0, 360, 48, col);
}

// ---------------------------------------------------------------- post-fx ---
// One shader body, two dialects: GLSL 330 on desktop, GLSL ES 1.00 on Android (OpenGL ES 2).
static std::string shaderSrc(const char *body) {
    const char *head = isAndroid()
        ? "#version 100\n#ifdef GL_FRAGMENT_PRECISION_HIGH\nprecision highp float;\n#else\nprecision mediump float;\n#endif\n"
          "#define VARYING varying\n#define TEX texture2D\n#define FRAG gl_FragColor\n"
        : "#version 330\n#define VARYING in\n#define TEX texture\nout vec4 finalColor;\n#define FRAG finalColor\n";
    return std::string(head) + "VARYING vec2 fragTexCoord;\nVARYING vec4 fragColor;\nuniform sampler2D texture0;\n" + body;
}

static const char *FS_BRIGHT = R"(
void main() {
  vec3 c = TEX(texture0, fragTexCoord).rgb;
  float l = max(c.r, max(c.g, c.b));
  FRAG = vec4(c * smoothstep(0.22, 0.85, l), 1.0);
})";

static const char *FS_BLUR = R"(
uniform vec2 dir;
void main() {
  vec2 uv = fragTexCoord;
  vec3 c = TEX(texture0, uv).rgb * 0.227027;
  c += (TEX(texture0, uv + dir).rgb + TEX(texture0, uv - dir).rgb) * 0.1945946;
  c += (TEX(texture0, uv + dir * 2.0).rgb + TEX(texture0, uv - dir * 2.0).rgb) * 0.1216216;
  c += (TEX(texture0, uv + dir * 3.0).rgb + TEX(texture0, uv - dir * 3.0).rgb) * 0.054054;
  c += (TEX(texture0, uv + dir * 4.0).rgb + TEX(texture0, uv - dir * 4.0).rgb) * 0.016216;
  FRAG = vec4(c, 1.0);
})";

static const char *FS_COMP = R"(
uniform sampler2D bloom;
uniform float aberr;
uniform float flash;
uniform float bloomStr;
void main() {
  vec2 uv = fragTexCoord;
  vec2 d = uv - 0.5;
  float a = aberr + 0.0012;
  vec3 col = vec3(TEX(texture0, uv + d * a).r, TEX(texture0, uv).g, TEX(texture0, uv - d * a).b);
  col += TEX(bloom, uv).rgb * bloomStr;
  float vig = smoothstep(1.05, 0.35, length(d * vec2(1.0, 0.85)) * 1.25);
  col *= mix(0.5, 1.0, vig);
  col *= 0.965 + 0.035 * sin(uv.y * 1440.0);
  col += vec3(flash);
  FRAG = vec4(min(col, vec3(1.0)), 1.0);
})";

Camera2D PostFX::camera(Vector2 shake, float rot) const {
    Camera2D c{};
    c.zoom = rs;
    c.offset = shake * rs;
    c.rotation = rot;
    return c;
}

void PostFX::init(float renderScale) {
    rs = renderScale;
    pw = (int)lroundf(VW * rs);
    ph = (int)lroundf(VH * rs);
    bright = LoadShaderFromMemory(nullptr, shaderSrc(FS_BRIGHT).c_str());
    blur = LoadShaderFromMemory(nullptr, shaderSrc(FS_BLUR).c_str());
    comp = LoadShaderFromMemory(nullptr, shaderSrc(FS_COMP).c_str());
    locDir = GetShaderLocation(blur, "dir");
    locBloom = GetShaderLocation(comp, "bloom");
    locAberr = GetShaderLocation(comp, "aberr");
    locFlash = GetShaderLocation(comp, "flash");
    locBloomStr = GetShaderLocation(comp, "bloomStr");
    scene = LoadRenderTexture(pw, ph);
    bloomA = LoadRenderTexture(VW / 2, VH / 2);  // bloom is a blur anyway: half the game space is plenty
    bloomB = LoadRenderTexture(VW / 2, VH / 2);
    out = LoadRenderTexture(pw, ph);
    for (RenderTexture2D *r : {&scene, &bloomA, &bloomB, &out}) SetTextureFilter(r->texture, TEXTURE_FILTER_BILINEAR);
}

void PostFX::unload() {
    for (RenderTexture2D *r : {&scene, &bloomA, &bloomB, &out}) UnloadRenderTexture(*r);
    UnloadShader(bright);
    UnloadShader(blur);
    UnloadShader(comp);
}

void PostFX::beginScene() {
    BeginTextureMode(scene);
    ClearBackground(C_BG);
}

void PostFX::endScene(float aberr, float flash, int bloomLevel) {
    EndTextureMode();
    // render textures are stored upside down; every copy uses a negative source height to keep one orientation
    Rectangle srcFull = {0, 0, (float)pw, -(float)ph}, srcHalf = {0, 0, VW / 2.f, -VH / 2.f};
    BeginTextureMode(bloomA);
    ClearBackground(BLACK);
    if (bloomLevel > 0) {
        BeginShaderMode(bright);
        DrawTexturePro(scene.texture, srcFull, {0, 0, VW / 2.f, VH / 2.f}, V(0, 0), 0, WHITE);
        EndShaderMode();
    }
    EndTextureMode();
    int passes = bloomLevel >= 2 ? 2 : (bloomLevel == 1 ? 1 : 0);
    for (int pass = 0; pass < passes; pass++) {
        float k = 1.0f + pass * 1.5f;
        Vector2 dh = V(k / (VW / 2.f), 0), dv = V(0, k / (VH / 2.f));
        BeginTextureMode(bloomB);
        ClearBackground(BLACK);
        BeginShaderMode(blur);
        SetShaderValue(blur, locDir, &dh, SHADER_UNIFORM_VEC2);
        DrawTextureRec(bloomA.texture, srcHalf, V(0, 0), WHITE);
        EndShaderMode();
        EndTextureMode();
        BeginTextureMode(bloomA);
        ClearBackground(BLACK);
        BeginShaderMode(blur);
        SetShaderValue(blur, locDir, &dv, SHADER_UNIFORM_VEC2);
        DrawTextureRec(bloomB.texture, srcHalf, V(0, 0), WHITE);
        EndShaderMode();
        EndTextureMode();
    }
    float bloomStr = bloomLevel > 0 ? 1.7f : 0.f;
    BeginTextureMode(out);
    BeginShaderMode(comp);
    SetShaderValueTexture(comp, locBloom, bloomA.texture);
    SetShaderValue(comp, locAberr, &aberr, SHADER_UNIFORM_FLOAT);
    SetShaderValue(comp, locFlash, &flash, SHADER_UNIFORM_FLOAT);
    SetShaderValue(comp, locBloomStr, &bloomStr, SHADER_UNIFORM_FLOAT);
    DrawTextureRec(scene.texture, srcFull, V(0, 0), WHITE);
    EndShaderMode();
    EndTextureMode();
}

void PostFX::present(float scale, Vector2 offs) {
    ClearBackground(BLACK);
    DrawTexturePro(out.texture, {0, 0, (float)pw, -(float)ph}, {offs.x, offs.y, VW * scale, VH * scale}, V(0, 0), 0, WHITE);
}

void PostFX::saveShot(const std::string &path) {
    Image img = LoadImageFromTexture(out.texture);
    ImageFlipVertical(&img);
    ExportImage(img, path.c_str());
    UnloadImage(img);
}
