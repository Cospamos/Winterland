// Winterland - живая зимняя сцена на рабочем столе. Автор: Cospamos, https://github.com/Cospamos
// Окно сцены живёт внутри рабочего стола: над обоями, но под значками. Клики ловит маленькое невидимое
// окошко, которое появляется под курсором только над тем, на что можно нажать, и никогда - над значком.
// Стол закрыт окнами - ничего не рисуем. Обои и настройки Windows не меняются.
//   WinterlandScene.exe                             - обычная работа (вторая копия сразу выходит)
//   WinterlandScene.exe --shot файл.jpg <час> <сек> - кадр в файл
//   событие Local\\Winterland.Stop                   - сохраниться и закрыться
#define NOMINMAX
#include <windows.h>
#include <windowsx.h>
#include <shellapi.h>
#include <appmodel.h>
#include <d3d11.h>
#include <dxgi1_3.h>
#include <oleacc.h>
#include <atomic>
#include <mutex>
#include <thread>
#include <d3dcompiler.h>
#include <wincodec.h>
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <fstream>
#include <map>
#include <random>
#include <sstream>
#include <string>
#include <vector>
using std::vector; using std::string; using std::wstring;

static const float BW = 1920, BH = 1080, PI = 3.14159265f;
static float clampf(float v, float a, float b) { return v < a ? a : v > b ? b : v; }
static float sat(float v) { return clampf(v, 0, 1); }
static float mix(float a, float b, float t) { return a + (b - a) * t; }
static float smooth(float a, float b, float v) { float t = sat((v - a) / (b - a)); return t * t * (3 - 2 * t); }
static std::mt19937 rng{ std::random_device{}() };
static float rf(float a, float b) { return std::uniform_real_distribution<float>(a, b)(rng); }
static int ri(int a, int b) { return std::uniform_int_distribution<int>(a, b)(rng); }
static float hash1(float n) { float s = sinf(n * 127.1f) * 43758.5453f; return s - floorf(s); }
static float vnoise(float x) { float i = floorf(x), f = x - i; f = f * f * (3 - 2 * f); return mix(hash1(i), hash1(i + 1), f); }
static float elastic(float t) { t = sat(t); return t >= 1 ? 1 : 1 - powf(2, -9 * t) * cosf(t * 13); }

struct C { float r, g, b, a; };
static C rgb(int r, int g, int b, float a = 1) { return { r / 255.f, g / 255.f, b / 255.f, a }; }
static C mul(C c, C k) { return { c.r * k.r, c.g * k.g, c.b * k.b, c.a * k.a }; }
static C mixc(C a, C b, float t) { return { mix(a.r, b.r, t), mix(a.g, b.g, t), mix(a.b, b.b, t), mix(a.a, b.a, t) }; }
static C fade(C c, float a) { c.a *= a; return c; }

static wstring Dir, Data;      // папка программы и папка для своих записей (в пакете из Store первая только для чтения)
static bool packaged() { UINT32 n = 0; return GetCurrentPackageFullName(&n, nullptr) != APPMODEL_ERROR_NO_PACKAGE; }

static void logf(const char* what, HRESULT hr = 0) {
    SYSTEMTIME t; GetLocalTime(&t);
    if (FILE* f = _wfopen((Data + L"\\winterland.log").c_str(), L"a")) {
        fprintf(f, "%04d-%02d-%02d %02d:%02d:%02d  %s 0x%08X\n", t.wYear, t.wMonth, t.wDay, t.wHour, t.wMinute, t.wSecond, what, (unsigned)hr); fclose(f);
    }
}
struct Fatal { const char* what; HRESULT hr; };
static void ck(HRESULT hr, const char* what) { if (FAILED(hr)) throw Fatal{ what, hr }; }

// ================================================================ рисование
struct V { float x, y, u, v; C c; float q[4]; };
struct Cmd { int tex; UINT start, count; };
struct M { float a = 1, b = 0, c = 0, d = 1, x = 0, y = 0; };
static M cur;
static M mulm(const M& p, const M& q) { return { p.a * q.a + p.c * q.b, p.b * q.a + p.d * q.b, p.a * q.c + p.c * q.d, p.b * q.c + p.d * q.d, p.a * q.x + p.c * q.y + p.x, p.b * q.x + p.d * q.y + p.y }; }
struct Tf { M old; Tf(M m) : old(cur) { cur = mulm(cur, m); } ~Tf() { cur = old; } Tf(const Tf&) = delete; };
static M move(float x, float y) { M m; m.x = x; m.y = y; return m; }
static M place(float x, float y, float rot, float sx, float sy) { float c = cosf(rot), s = sinf(rot); return { c * sx, s * sx, -s * sy, c * sy, x, y }; }
static M skewAt(float y0, float k) { M m; m.c = k; m.x = -k * y0; return m; }        // сдвиг верха относительно основания y0

static vector<V> vb; static vector<Cmd> cmds;
struct Sprite { int tex = -1; float x = 0, y = 0, w = 0, h = 0; };
static vector<ID3D11ShaderResourceView*> texs;
static std::map<string, Sprite> spr;
static void need(int tex) { if (cmds.empty() || (tex >= 0 && cmds.back().tex != tex && cmds.back().tex >= 0)) cmds.push_back({ tex, (UINT)vb.size(), 0 }); else if (tex >= 0) cmds.back().tex = tex; }
static V vtx(float x, float y, float u, float v, C c, float q0, float q1 = 0, float q2 = 0, float q3 = 0) { return { cur.a * x + cur.c * y + cur.x, cur.b * x + cur.d * y + cur.y, u, v, c, { q0, q1, q2, q3 } }; }
static void tri(const V& a, const V& b, const V& c) { vb.push_back(a); vb.push_back(b); vb.push_back(c); cmds.back().count += 3; }
static void quad4(const V& a, const V& b, const V& c, const V& d) { tri(a, b, c); tri(c, b, d); }        // a b / c d

struct Grade { C g; C l; };                                                    // множитель и добавка цвета слоя
static void sprite(const Sprite& s, const Grade& k, float al = 1) {
    if (s.tex < 0) return;
    need(s.tex); C c = k.g; c.a = al;
    quad4(vtx(s.x, s.y, 0, 0, c, 0, k.l.r, k.l.g, k.l.b), vtx(s.x + s.w, s.y, 1, 0, c, 0, k.l.r, k.l.g, k.l.b), vtx(s.x, s.y + s.h, 0, 1, c, 0, k.l.r, k.l.g, k.l.b), vtx(s.x + s.w, s.y + s.h, 1, 1, c, 0, k.l.r, k.l.g, k.l.b));
}
static void shape(float x, float y, float rx, float ry, C c, float mode, float q1 = 0, float q2 = 0, float q3 = 0) {
    need(-1);
    quad4(vtx(x - rx, y - ry, -1, -1, c, mode, q1, q2, q3), vtx(x + rx, y - ry, 1, -1, c, mode, q1, q2, q3), vtx(x - rx, y + ry, -1, 1, c, mode, q1, q2, q3), vtx(x + rx, y + ry, 1, 1, c, mode, q1, q2, q3));
}
static float scaleNow() { return std::max(.01f, sqrtf(fabsf(cur.a * cur.d - cur.b * cur.c))); }
static void disc(float x, float y, float rx, float ry, C c, float soft = -1) { shape(x, y, rx, ry, c, 2, soft < 0 ? sat(1.4f / (std::min(rx, ry) * scaleNow() + .01f)) : soft); }
static void glow(float x, float y, float r, C c, float p = 2) { shape(x, y, r, r, c, 3, p); }
static void glowE(float x, float y, float rx, float ry, C c, float p = 2) { shape(x, y, rx, ry, c, 3, p); }
static void snowball(float x, float y, float r, float rot, C c) { shape(x, y, r, r, c, 4, rot, sat(1.4f / (r * scaleNow() + .01f))); }
static V sv(float x, float y, C c) { return vtx(x, y, 0, 0, c, 1); }
static void poly3(float x1, float y1, float x2, float y2, float x3, float y3, C c) { need(-1); tri(sv(x1, y1, c), sv(x2, y2, c), sv(x3, y3, c)); }
static void rect(float x0, float y0, float x1, float y1, C a, C b) { need(-1); quad4(sv(x0, y0, a), sv(x1, y0, a), sv(x0, y1, b), sv(x1, y1, b)); }
static void line(float x1, float y1, float x2, float y2, float w1, float w2, C c, bool caps = true) {
    float dx = x2 - x1, dy = y2 - y1, l = sqrtf(dx * dx + dy * dy); if (l < .001f) return;
    float nx = -dy / l / 2, ny = dx / l / 2; need(-1);
    quad4(sv(x1 + nx * w1, y1 + ny * w1, c), sv(x2 + nx * w2, y2 + ny * w2, c), sv(x1 - nx * w1, y1 - ny * w1, c), sv(x2 - nx * w2, y2 - ny * w2, c));
    if (caps && c.a > .99f) { disc(x1, y1, w1 / 2, w1 / 2, c); disc(x2, y2, w2 / 2, w2 / 2, c); }
}
static void addLine(float x1, float y1, float x2, float y2, float w, C c) {     // светящийся штрих, гаснет к (x2, y2)
    float dx = x2 - x1, dy = y2 - y1, l = sqrtf(dx * dx + dy * dy); if (l < .001f) return;
    float nx = -dy / l * w / 2, ny = dx / l * w / 2; need(-1); C z = c; z.a = 0;
    quad4(vtx(x1 + nx, y1 + ny, 0, 0, c, 8), vtx(x2, y2, 0, 0, z, 8), vtx(x1 - nx, y1 - ny, 0, 0, c, 8), vtx(x2, y2, 0, 0, z, 8));
}
static void star5(float x, float y, float R, float rot, C c) {
    need(-1); V p[10];
    for (int i = 0; i < 10; i++) { float r = i % 2 ? R * .45f : R, t = rot + i * PI / 5; p[i] = sv(x + r * sinf(t), y - r * cosf(t), c); }
    V o = sv(x, y, c); for (int i = 0; i < 10; i++) tri(o, p[i], p[(i + 1) % 10]);
}

// ================================================================ шейдеры
static const char* HLSL = R"(
cbuffer K : register(b0) { float4 vp; float4 scr; float4 body; float4 env; };   // k,ox,oy,time | W,H,день,закат | x,y,солнце?,высота | сияние,звёзды,свет,ветер
Texture2D T : register(t0); SamplerState Sm : register(s0);
struct I { float4 p : SV_Position; float2 u : TEXCOORD0; float4 c : COLOR; float4 q : TEXCOORD1; };
I vs(float2 p : POSITION, float2 u : TEXCOORD0, float4 c : COLOR, float4 q : TEXCOORD1) {
    I o; float2 s = (p * vp.x + vp.yz) / scr.xy; o.p = float4(s.x * 2 - 1, 1 - s.y * 2, 0, 1); o.u = u; o.c = c; o.q = q; return o; }
float h1(float n) { return frac(sin(n * 127.1) * 43758.5453); }
float h2(float2 p) { return frac(sin(dot(p, float2(127.1, 311.7))) * 43758.5453); }
float vn(float x, float s) { float i = floor(x), f = x - i; f = f * f * (3 - 2 * f); return lerp(h1(i + s * 57.31), h1(i + 1 + s * 57.31), f); }
float vn2(float2 x) { float2 i = floor(x), f = x - i; f = f * f * (3 - 2 * f); return lerp(lerp(h2(i), h2(i + float2(1, 0)), f.x), lerp(h2(i + float2(0, 1)), h2(i + 1), f.x), f.y); }
float3 stars(float2 p, float cell, float dens, float t) {
    float2 g = floor(p / cell); float r = h2(g); if (r > dens) return 0;
    float2 c = (g + .15 + .7 * float2(h2(g + 7.3), h2(g + 3.1))) * cell; float R = lerp(.7, 1.9, pow(h2(g + 1.7), 3)); float d = length(p - c);
    float tw = .62 + .38 * sin(t * (1 + 3 * h2(g + 5.5)) + 40 * r); return saturate(1.15 * R - d * .8) * tw * lerp(.5, 1, h2(g + 9.1)) * float3(.94, .96, 1); }
float3 sky(float2 uv) {
    float y = uv.y, t = vp.w, D = scr.z; float2 P = uv * float2(1920, 1080);
    float3 n = y < .35 ? lerp(float3(5, 14, 26), float3(9, 32, 46), y / .35) : y < .6 ? lerp(float3(9, 32, 46), float3(24, 66, 74), (y - .35) / .25) : lerp(float3(24, 66, 74), float3(74, 104, 98), saturate((y - .6) / .15));
    float3 d = y < .4 ? lerp(float3(72, 138, 214), float3(134, 190, 238), y / .4) : lerp(float3(134, 190, 238), float3(226, 239, 248), saturate((y - .4) / .3));
    float3 k = y < .32 ? lerp(float3(38, 44, 92), float3(120, 80, 128), y / .32) : lerp(float3(120, 80, 128), float3(252, 160, 92), saturate((y - .32) / .3));
    float3 c = lerp(n * env.z, d, D); c = lerp(c, k, scr.w * .85); c /= 255;
    if (env.y > .01) { float fadeY = saturate(1.25 - y * 1.9); c += (stars(P, 26, .20, t) + stars(P + 411, 61, .32, t * .7)) * env.y * fadeY; }
    if (env.x > .01) {
        float3 col[3] = { float3(60, 220, 150), float3(70, 150, 210), float3(190, 80, 150) }; float B[3] = { .36, .28, .22 }, A[3] = { .13, .10, .08 }, W[3] = { .55, .35, .24 };
        for (int i = 0; i < 3; i++) {
            float x = uv.x, s = 3 + i * 1.7;
            float l = B[i] + A[i] * (vn(x * 5 + t * (.045 + .02 * i), s) - .5) * 2 + .02 * sin(14 * x + t * (.35 - .1 * i)) + .012 * sin(33 * x - t * .6);
            float q = x + .006 * sin(t * .5 + x * 21) + t * .0022 * (i == 1 ? -1 : 1);
            float ray = .55 + .45 * vn(q * 160 + t * .25, s + 9) * vn(q * 37 - t * .35, s + 5) * 2;
            float e = l - y; float a = e > 0 ? exp(-e / (.10 + .03 * sin(t * .23 + x * 5 + i))) : exp(e / .012);
            a *= ray * W[i] * (.30 + .70 * vn(x * 4 - t * .07 * (i + 1), s + 2)) * (.85 + .15 * sin(t * .4 + i * 2 + x * 9));
            c += a * col[i] / 255 * env.x; } }
    float2 v = (P - body.xy); float r = length(v);
    if (body.z > .5) { float w = saturate(body.w * 2 + .3); c += float3(1, .86, .58) * (.55 * exp(-r / 90) + .28 * exp(-r / 420)) * w; }
    else { float w = exp(-r * r / (2 * 105 * 105)); float3 g = float3(.47, .51, .43) * w * .95 * env.z; c = 1 - (1 - c) * (1 - g); }
    return c + (h2(P + frac(t)) - .5) * .008; }
float4 ps(I i) : SV_Target {
    int m = (int)(i.q.x + .5); float r = length(i.u);
    if (m == 0) { float4 t = T.Sample(Sm, i.u); return float4(saturate(t.rgb * i.c.rgb + i.q.yzw * t.a), t.a) * i.c.a; }
    if (m == 1) return float4(i.c.rgb * i.c.a, i.c.a);
    if (m == 2) { float a = i.c.a * (1 - smoothstep(1 - i.q.y, 1, r)); return float4(i.c.rgb * a, a); }
    if (m == 3) { float a = pow(saturate(1 - r), i.q.y) * i.c.a; return float4(i.c.rgb * a, 0); }
    if (m == 4) { float a = i.c.a * (1 - smoothstep(1 - i.q.z, 1, r)); if (a <= 0) return 0; float z = sqrt(saturate(1 - r * r));
        float l = dot(float3(i.u, z), normalize(float3(-.38, -.62, .62))); float s = sin(i.q.y), c = cos(i.q.y); float2 w = float2(i.u.x * c + i.u.y * s, i.u.y * c - i.u.x * s) * (1.5 - .5 * z);
        float n = vn2(w * 4 + 9) * .6 + vn2(w * 11 + 3) * .4 - .5; float3 col = lerp(float3(.66, .76, .86), float3(.975, .985, 1), smoothstep(-.35, .55, l + n * .22));
        return float4(col * i.c.rgb * a, a); }
    if (m == 5) { float a = abs(frac(atan2(i.u.y, i.u.x) / 1.0471976 + .5) - .5) * 1.0471976; float2 p = r * float2(cos(a), sin(a)); float2 dr = float2(.62, .78);
        float d = p.y; float2 q = p - float2(.48, 0); d = min(d, length(q - dr * clamp(dot(q, dr), 0, .30))); q = p - float2(.74, 0); d = min(d, length(q - dr * clamp(dot(q, dr), 0, .18)));
        float k = i.c.a * (1 - smoothstep(.03, .03 + i.q.y, d)) * step(r, .96); return float4(i.c.rgb * k, k); }
    if (m == 6) return float4(saturate(sky(i.u)), 1);
    if (m == 7) { float2 g = i.u; float a = .28 * saturate(g.x * g.x * .8 + g.y * g.y * .5 - .25); return float4(0, 0, 0, a); }
    return float4(i.c.rgb * i.c.a, 0); }
)";

// ================================================================ устройство
static ID3D11Device* dev; static ID3D11DeviceContext* ctx; static IDXGISwapChain1* sc;
static ID3D11Texture2D* msTex; static ID3D11RenderTargetView* msRtv; static ID3D11Buffer *vbuf, *cbuf; static size_t vcap = 0;
static IWICImagingFactory* wic; static int SW = 1920, SH = 1080, SX = 0, SY = 0; static float vk = 1, vox = 0, voy = 0;

static void initDevice(HWND w) {
    const D3D_FEATURE_LEVEL FL = D3D_FEATURE_LEVEL_11_0;
    ck(D3D11CreateDevice(nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr, D3D11_CREATE_DEVICE_BGRA_SUPPORT, &FL, 1, D3D11_SDK_VERSION, &dev, nullptr, &ctx), "D3D11");
    if (w) {
        IDXGIDevice1* gd; ck(dev->QueryInterface(&gd), "DXGI"); gd->SetMaximumFrameLatency(1);
        IDXGIAdapter* ad; gd->GetAdapter(&ad); IDXGIFactory2* f; ck(ad->GetParent(IID_PPV_ARGS(&f)), "factory");
        DXGI_SWAP_CHAIN_DESC1 d{}; d.Width = SW; d.Height = SH; d.Format = DXGI_FORMAT_B8G8R8A8_UNORM; d.SampleDesc.Count = 1; d.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
        d.BufferCount = 2; d.SwapEffect = DXGI_SWAP_EFFECT_FLIP_SEQUENTIAL; d.AlphaMode = DXGI_ALPHA_MODE_IGNORE;
        ck(f->CreateSwapChainForHwnd(dev, w, &d, nullptr, nullptr, &sc), "swapchain"); f->MakeWindowAssociation(w, DXGI_MWA_NO_WINDOW_CHANGES | DXGI_MWA_NO_ALT_ENTER);
        f->Release(); ad->Release(); gd->Release();
    }
    D3D11_TEXTURE2D_DESC m{ (UINT)SW, (UINT)SH, 1, 1, DXGI_FORMAT_B8G8R8A8_UNORM, { 4, 0 }, D3D11_USAGE_DEFAULT, D3D11_BIND_RENDER_TARGET };
    ck(dev->CreateTexture2D(&m, nullptr, &msTex), "msaa"); ck(dev->CreateRenderTargetView(msTex, nullptr, &msRtv), "rtv");
    ID3DBlob *a = nullptr, *b = nullptr, *e = nullptr; ID3D11VertexShader* v; ID3D11PixelShader* p;
    if (FAILED(D3DCompile(HLSL, strlen(HLSL), nullptr, nullptr, nullptr, "vs", "vs_5_0", D3DCOMPILE_OPTIMIZATION_LEVEL3, 0, &a, &e))) { if (e) logf((char*)e->GetBufferPointer()); throw Fatal{ "vs", E_FAIL }; }
    if (FAILED(D3DCompile(HLSL, strlen(HLSL), nullptr, nullptr, nullptr, "ps", "ps_5_0", D3DCOMPILE_OPTIMIZATION_LEVEL3, 0, &b, &e))) { if (e) logf((char*)e->GetBufferPointer()); throw Fatal{ "ps", E_FAIL }; }
    ck(dev->CreateVertexShader(a->GetBufferPointer(), a->GetBufferSize(), nullptr, &v), "vs"); ck(dev->CreatePixelShader(b->GetBufferPointer(), b->GetBufferSize(), nullptr, &p), "ps");
    D3D11_INPUT_ELEMENT_DESC il[] = { { "POSITION", 0, DXGI_FORMAT_R32G32_FLOAT, 0, 0, D3D11_INPUT_PER_VERTEX_DATA, 0 }, { "TEXCOORD", 0, DXGI_FORMAT_R32G32_FLOAT, 0, 8, D3D11_INPUT_PER_VERTEX_DATA, 0 },
        { "COLOR", 0, DXGI_FORMAT_R32G32B32A32_FLOAT, 0, 16, D3D11_INPUT_PER_VERTEX_DATA, 0 }, { "TEXCOORD", 1, DXGI_FORMAT_R32G32B32A32_FLOAT, 0, 32, D3D11_INPUT_PER_VERTEX_DATA, 0 } };
    ID3D11InputLayout* l; ck(dev->CreateInputLayout(il, 4, a->GetBufferPointer(), a->GetBufferSize(), &l), "layout");
    D3D11_BUFFER_DESC cb{ 64, D3D11_USAGE_DYNAMIC, D3D11_BIND_CONSTANT_BUFFER, D3D11_CPU_ACCESS_WRITE }; ck(dev->CreateBuffer(&cb, nullptr, &cbuf), "cb");
    D3D11_BLEND_DESC bd{}; auto& r = bd.RenderTarget[0]; r.BlendEnable = TRUE; r.SrcBlend = r.SrcBlendAlpha = D3D11_BLEND_ONE; r.DestBlend = r.DestBlendAlpha = D3D11_BLEND_INV_SRC_ALPHA; r.BlendOp = r.BlendOpAlpha = D3D11_BLEND_OP_ADD; r.RenderTargetWriteMask = 15;
    ID3D11BlendState* bs; ck(dev->CreateBlendState(&bd, &bs), "blend");
    D3D11_RASTERIZER_DESC rd{}; rd.FillMode = D3D11_FILL_SOLID; rd.CullMode = D3D11_CULL_NONE; rd.DepthClipEnable = TRUE; rd.MultisampleEnable = TRUE; ID3D11RasterizerState* rs; ck(dev->CreateRasterizerState(&rd, &rs), "raster");
    D3D11_SAMPLER_DESC sd{}; sd.Filter = D3D11_FILTER_MIN_MAG_MIP_LINEAR; sd.AddressU = sd.AddressV = sd.AddressW = D3D11_TEXTURE_ADDRESS_CLAMP; sd.MaxLOD = D3D11_FLOAT32_MAX; ID3D11SamplerState* ss; ck(dev->CreateSamplerState(&sd, &ss), "sampler");
    D3D11_VIEWPORT vpt{ 0, 0, (float)SW, (float)SH, 0, 1 }; ctx->RSSetViewports(1, &vpt); ctx->RSSetState(rs); ctx->OMSetBlendState(bs, nullptr, ~0u); ctx->IASetInputLayout(l); ctx->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
    ctx->VSSetShader(v, nullptr, 0); ctx->PSSetShader(p, nullptr, 0); ctx->VSSetConstantBuffers(0, 1, &cbuf); ctx->PSSetConstantBuffers(0, 1, &cbuf); ctx->PSSetSamplers(0, 1, &ss);
    vk = std::max(SW / BW, SH / BH); vox = (SW - BW * vk) / 2; voy = SH - BH * vk;
}
static int loadTex(const wstring& file) {
    IWICBitmapDecoder* d = nullptr; IWICBitmapFrameDecode* f; IWICFormatConverter* c; UINT w, h;
    ck(wic->CreateDecoderFromFilename(file.c_str(), nullptr, GENERIC_READ, WICDecodeMetadataCacheOnDemand, &d), "png"); d->GetFrame(0, &f); wic->CreateFormatConverter(&c);
    ck(c->Initialize(f, GUID_WICPixelFormat32bppPBGRA, WICBitmapDitherTypeNone, nullptr, 0, WICBitmapPaletteTypeCustom), "png fmt"); c->GetSize(&w, &h);
    vector<BYTE> px((size_t)w * h * 4); ck(c->CopyPixels(nullptr, w * 4, (UINT)px.size(), px.data()), "png px");
    D3D11_TEXTURE2D_DESC t{ w, h, 0, 1, DXGI_FORMAT_B8G8R8A8_UNORM, { 1, 0 }, D3D11_USAGE_DEFAULT, D3D11_BIND_SHADER_RESOURCE | D3D11_BIND_RENDER_TARGET, 0, D3D11_RESOURCE_MISC_GENERATE_MIPS };
    ID3D11Texture2D* x; ck(dev->CreateTexture2D(&t, nullptr, &x), "tex"); ctx->UpdateSubresource(x, 0, nullptr, px.data(), w * 4, 0);
    ID3D11ShaderResourceView* s; ck(dev->CreateShaderResourceView(x, nullptr, &s), "srv"); ctx->GenerateMips(s); x->Release(); c->Release(); f->Release(); d->Release(); texs.push_back(s); return (int)texs.size() - 1;
}

// ================================================================ мир
struct Light { float x, y, r; C c; };
struct Ball { float x, r, rot, vx; float still = 0; };
struct Part { int kind; float x, y, vx, vy, r, life, max, g; C c; float rot = 0, vr = 0, m = 0, floor = 1e9f; int own = -1; };
enum { P_PUFF, P_CONF, P_SPARK, P_CHUNK, P_DRIFT, P_CLOUD };
struct Debris { int kind; float x, y, vx, vy, rot, vr, k, floor, life; };
enum { D_BALL, D_HAT, D_CARROT, D_STICK, D_DOT, D_SCARF };
struct Snowman {
    float x, y, k; bool bg; float t = 99;                                       // t < 99 - идёт сборка
    float bx[3]{}, br[3]{}; bool boom = false;
    float carrot = 1, carrotWait = 0, hatY = 0, hatV = 0, hatT = 0, hatDur = 1, arm[2]{ 9, 9 }, shiver = 9, blink = 4, blinkT = 9, look = 0;
};
struct Walker { int type; float x, dir, v, phase, hold, stopAt, jump; bool stopped; };
struct House { float x, y, w, dn, h, rh, ov, th; float T[2][25]{}; float todo = 0, vel = 0, spill[2]{}; int clicks = 0; bool slid = false, fresh = true; float base[81]{}, pile[81]{}; float jig = 9; vector<Light> li; vector<Walker> who; float next = 3, attic = 20, atticT = 99, cat = 30, catT = 99, seed; };
struct Gift { float x, y, w, h; float jig = 9; int clicks = 0; float clickT = 0, open = -1; int toy = -1; bool done = false, conf = false; float hop = 9; };
struct Wig { float x, y, t, amp; };
struct Squirrel { float x, y, t; bool flip; };
struct Flake { int kind; bool back; float x, y, r, v, ph, a; };
struct Bird { float x, y, v, ph, s; };

static vector<House> houses; static vector<Gift> gifts; static vector<Light> treeLi; static vector<Wig> wigs; static vector<Squirrel> sqs; static vector<Ball> balls; static vector<Part> parts; static vector<Debris> debris;
static vector<Snowman> men; static Snowman bgs; static vector<Flake> flakes; static vector<Bird> birds; static vector<std::array<float, 3>> pines; static float hillY[3][241];
static float tx = 921.6f, ty = 999, th = 640; static double T = 0; static float gHour = -1; static bool snowOn = true, headless = false;
static const int DN = 482; static const float DS = 4; static float dh[DN], dcap[DN], ds[DN], dstir[DN];
static float wind = 0, gustT = 25, gustA = -1, gustDur = 4, gustStr = 1; static int held = -1; static float idle = 0, rollT = 0, curX = -1, curY = 0, curSp = 0, mvx = 0; static bool curFree = false;
static float starA = 0, starV = 0; static float meteorT = 18, meteorA = -1, mx0, my0, birdT = 6, hareT = 25, hareX = -1, hareDir = 1, harePh = 0, hareRun = 0;
static bool dirty = false;

static float hillAt(int i, float x) { float p = clampf(x / 8, 0, 239.99f); int n = (int)p; return mix(hillY[i][n], hillY[i][n + 1], p - n); }
static float surf(float x) { float p = clampf(x / DS, 0, DN - 1.01f); int n = (int)p; return mix(ds[n], ds[n + 1], p - n); }
static float treeHalf(float y) { return std::max(0.f, (y - (ty - th)) / (th * .92f)) * th * .31f; }

static void part(int kind, float x, float y, float vx, float vy, float r, float life, float g, C c, float floor = 1e9f) { if (parts.size() < 1400) parts.push_back({ kind, x, y, vx, vy, r, life, life, g, c, rf(0, 6), rf(-9, 9), 0, floor }); }
static const C WHITE = { .96f, .98f, 1, 1 };
static void puffs(float x, float y, float spread, int n, float v, float floor) { for (int i = 0; i < n; i++) { float a = rf(0, 2 * PI), s = v * sqrtf(rf(.05f, 1)); part(P_PUFF, x + rf(-spread, spread), y + rf(-spread, spread) * .7f, cosf(a) * s, sinf(a) * s - v * .25f, rf(1.2f, 3.6f), rf(.5f, 1.3f), 320, WHITE, floor); } }
static void cloud(float x, float y, float r, int n, float v) { for (int i = 0; i < n; i++) { float a = rf(0, 2 * PI); part(P_CLOUD, x + cosf(a) * r * .4f, y + sinf(a) * r * .4f, cosf(a) * v * rf(.3f, 1), sinf(a) * v * rf(.3f, 1), r * rf(.35f, .8f), rf(.6f, 1.2f), -20, fade(WHITE, .5f)); } }

// ---------------------------------------------------------------- небесное тело и свет
struct Body { float x, y; bool sun; float ux[2]{ -1, -1 }, uy[2]{}; bool drag = false; } sky;
static struct { float D, dusk, moon, stars, aurora, alt, night; C mulc; } env;
static float hourNow() { if (gHour >= 0) return gHour; SYSTEMTIME t; GetLocalTime(&t); return t.wHour + t.wMinute / 60.f + t.wSecond / 3600.f; }
static const float DAY_A = 7.5f, DAY_B = 17.f;                                  // восход и закат
static void bodyTarget(bool sun, float& x, float& y) {
    if (sky.ux[sun] >= 0) { x = sky.ux[sun]; y = sky.uy[sun]; return; }         // поставили рукой
    if (!sun) { x = BW * .80f; y = BH * .17f; return; }
    float p = sat((hourNow() - DAY_A) / (DAY_B - DAY_A)); x = BW * mix(.10f, .90f, p); y = BH * mix(.60f, .11f, powf(sinf(PI * p), .75f));
}
static void bodyStep(float dt, bool snap) {
    float h = hourNow(); bool want = h >= DAY_A && h < DAY_B;
    if (snap) { sky.sun = want; bodyTarget(want, sky.x, sky.y); }
    if (!sky.drag) {
        float x, y; bodyTarget(sky.sun, x, y);
        if (want != sky.sun) { x = sky.x; y = BH * .86f; if (sky.y > BH * .84f) { sky.sun = want; bodyTarget(want, x, y); sky.x = x; } }   // садится за горы, встаёт другое
        float k = 1 - expf(-dt * (want != sky.sun ? .35f : .8f)); sky.x += (x - sky.x) * k; sky.y += (y - sky.y) * k;
        if (want != sky.sun) sky.y += 18 * dt;
    }
    float a = (BH * .62f - sky.y) / (BH * .48f); env.alt = a;
    env.D = sky.sun ? smooth(.08f, .55f, a) : 0; env.dusk = sky.sun ? expf(-powf((a - .26f) / .20f, 2)) : 0;
    env.moon = sky.sun ? .74f : mix(.60f, 1.05f, sat(a)) + .14f * smooth(.9f, 1.2f, a);
    env.stars = sky.sun ? 1 - smooth(.06f, .34f, a) : 1; env.night = 1 - env.D;
    float au = sky.sun ? 0.f : smooth(-.1f, .25f, a); env.aurora += (au - env.aurora) * (snap ? 1 : 1 - expf(-dt * 1.2f));
    float d = env.dusk * .7f; env.mulc = { mix(1, 1.12f, d), mix(1, .90f, d), mix(1, .82f, d), 1 };
}
static Grade grade(float r, float g, float b, float l = 0, float l2 = -1, float l3 = -1) {
    float D = env.D, n = env.moon; if (l2 < 0) l2 = l3 = l; C m = env.mulc;
    return { { mix(n, r, D) * m.r, mix(n, g, D) * m.g, mix(n, b, D) * m.b, 1 }, { l * D, l2 * D, l3 * D, 0 } };
}
static C snowC(float dark = 0) { float n = mix(.84f + .12f * sat(env.moon), 1.02f, env.D); C c = mixc({ .955f, .975f, .99f, 1 }, { .70f, .80f, .89f, 1 }, dark); c = mul(c, { n, n, n, 1 }); return mul(c, mixc({ 1, 1, 1, 1 }, env.mulc, .6f)); }
static C lit(C c, float day = 1.08f) { float n = mix(.86f + .1f * env.moon, day, env.D); return mul(mul(c, { n, n, n, 1 }), mixc({ 1, 1, 1, 1 }, env.mulc, .5f)); }

// ---------------------------------------------------------------- сугроб внизу
static void stir(float a, float b) { for (int i = std::max(0, (int)(a / DS) - 6); i <= std::min(DN - 1, (int)(b / DS) + 6); i++) dstir[i] = 1.4f; }
static void deposit(float x, float area, float s, bool live = true) {
    if (live) stir(x - 3 * s, x + 3 * s);
    int c = (int)roundf(x / DS), n = (int)ceilf(2.6f * s / DS); float k = area / (s * 2.5066f);
    for (int i = std::max(0, c - n); i <= std::min(DN - 1, c + n); i++) { float d = (i - c) * DS / s; dh[i] = std::min(100.f, dh[i] + k * expf(-d * d / 2)); }
}
static float scoop(float a, float b, float partK, float keep) {                 // край полосы - плавный: без обрывов и острых гребней
    float got = 0, m = (a + b) / 2, hw = (b - a) / 2 + 14;
    for (int i = std::max(0, (int)((m - hw) / DS)); i <= std::min(DN - 1, (int)((m + hw) / DS)); i++) { float u = fabsf(i * DS - m) / hw, w = u >= 1 ? 0 : .5f + .5f * cosf(PI * u); float t = std::max(0.f, dh[i] - keep) * partK * w; dh[i] -= t; got += t * DS; }
    if (got > .5f) stir(a, b); return got;
}
static void driftGrow(float sec) { for (int i = 0; i < DN; i++) if (dh[i] < dcap[i]) dh[i] = std::min(dcap[i], dh[i] + .16f * sec * (1.15f - dh[i] / dcap[i])); }
static void driftSettle(float dt) {
    float f = std::min(1.f, dt * 60);
    for (int p = 0; p < 2; p++) for (int i = 0; i < DN - 1; i++) { float d = dh[i] - dh[i + 1], lim = DS * .52f, m = (dstir[i] > 0 ? d * .06f * f : 0) + (d > lim ? (d - lim) * .3f : d < -lim ? (d + lim) * .3f : 0); dh[i] -= m; dh[i + 1] += m; }
    for (int i = 0; i < DN; i++) if (dstir[i] > 0) dstir[i] -= dt;
    static float t[DN]; memcpy(ds, dh, sizeof ds);
    for (int p = 0; p < 3; p++) { memcpy(t, ds, sizeof t); for (int i = 0; i < DN; i++) { auto g = [&](int j) { return t[std::max(0, std::min(DN - 1, j))]; }; ds[i] = (g(i - 2) + 2 * g(i - 1) + 3 * g(i) + 2 * g(i + 1) + g(i + 2)) / 9; } }
}
static void driftPuff(float x, float y, float vx, float vy, float m) { size_t n = parts.size(); part(P_DRIFT, x, y, vx, vy, rf(1.2f, 3.4f), 6, 620, WHITE); if (parts.size() > n) parts.back().m = m; else deposit(x, m, 16); }
static void ballBurst(float x, float y, float r) {
    float area = PI * r * r; deposit(x, area * .6f, r * 1.2f + 6); int n = (int)(14 + r);
    for (int i = 0; i < n; i++) { float a = rf(3.3f, 6.12f), v = rf(60, 330); driftPuff(x + cosf(a) * r * .6f, y + sinf(a) * r * .6f, cosf(a) * v, sinf(a) * v, area * .3f / n); }
    cloud(x, y, r, 6, 60);
}
static float ballY(const Ball& b) { return BH - surf(b.x) - b.r * .84f; }

// ---------------------------------------------------------------- снеговики
static void collapse(Snowman& s) {
    float k = s.k, d = mvx > 0 ? 1.f : -1.f; const float R[3] = { 54, 40, 28 }, Y[3] = { -32, -96, -143 };
    auto add = [&](int kind, float x, float y, float kk, float up) { debris.push_back({ kind, s.x + x * k, s.y + y * k, d * rf(120, 420) + rf(-90, 90), -rf(.5f, 1) * up, rf(-1, 1), d * rf(3, 11), kk, 0, 9 }); };
    for (int i = 0; i < 3; i++) add(D_BALL, 0, Y[i], R[i] * k, 160.f + i * 130);
    add(D_HAT, 0, -190, k, 620); add(D_CARROT, 16, -141, k, 420); add(D_STICK, -50, -98, k, 380); add(D_STICK, 50, -98, k, 420); add(D_SCARF, 0, -120, k, 330);
    for (float y : { -52.f, -74.f, -96.f }) add(D_DOT, 0, y, k, 300);
    puffs(s.x, s.y - 90 * k, 40 * k, 70, 300, 1e9f); cloud(s.x, s.y - 80 * k, 60 * k, 14, 150); dirty = true;
}
static void manStep(Snowman& s, float dt) {
    if (!s.bg) s.y += (BH - surf(s.x) + 7 - s.y) * std::min(1.f, dt * 5);
    if (s.t < 99) {
        s.t += dt;
        if (!s.boom && s.t >= 2.f) {
            s.boom = true; float cy = s.y - 85 * s.k; puffs(s.x, cy, 45 * s.k, 90, 330, 1e9f); cloud(s.x, cy, 80 * s.k, 22, 190);
            for (int i = 0; i < 26; i++) { float a = i / 26.f * 2 * PI; part(P_SPARK, s.x, cy, cosf(a) * rf(200, 340), sinf(a) * rf(200, 340), rf(3, 6), rf(.4f, .8f), 60, rgb(255, 236, 190)); }
            deposit(s.x - 55 * s.k, 260, 22); deposit(s.x + 55 * s.k, 260, 22);
        }
        if (s.t > 6.2f) { s.t = 99; s.arm[0] = s.arm[1] = 0; dirty = true; }
        return;
    }
    if (s.carrotWait > 0) { s.carrotWait -= dt; if (s.carrotWait <= 0) s.carrot = .001f; }
    else if (s.carrot < 1) s.carrot = std::min(1.f, s.carrot + dt * 1.6f);
    if (s.hatV != 0 || s.hatY > 0) { s.hatT += dt; s.hatV -= 620 * dt; s.hatY += s.hatV * dt; if (s.hatY <= 0) { s.hatY = 0; s.hatV = 0; s.shiver = .25f; } }
    for (float& a : s.arm) a += dt;
    s.shiver += dt; s.blinkT += dt; s.blink -= dt; if (s.blink <= 0) { s.blinkT = 0; s.blink = rf(0, 1) < .2f ? .28f : rf(3, 9); }
    float lk = curX < 0 ? 0 : clampf((curX - s.x) / 260, -1, 1); s.look += (lk - s.look) * std::min(1.f, dt * 4);
}
static int manHit(const Snowman& s, float x, float y) {                         // 1 тело 2 морковка 3 шляпа 4/5 ветки
    if (s.t < 99) return 0; float u = (x - s.x) / s.k, v = (y - s.y) / s.k;
    if (u > 0 && u < 38 && v > -152 && v < -130 && s.carrot > .5f) return 2;
    if (fabsf(u) < 36 && v > -208 && v < -159) return 3;
    if (fabsf(u) > 38 && fabsf(u) < 92 && v > -136 && v < -76) return u < 0 ? 4 : 5;
    if ((u * u + (v + 32) * (v + 32) < 54 * 54) || (u * u + (v + 96) * (v + 96) < 42 * 42) || (u * u + (v + 143) * (v + 143) < 30 * 30)) return 1; return 0;
}
static void manClick(Snowman& s, int p) {
    float fl = s.bg ? s.y : 1e9f;
    if (p == 2) { debris.push_back({ D_CARROT, s.x + 16 * s.k, s.y - 141 * s.k, 34, -60, .1f, 3.5f, s.k, s.bg ? s.y + 3 : 0, 5 }); s.carrot = 0; s.carrotWait = 2.5f; }
    else if (p == 3) { if (s.hatY <= 0) { s.hatV = 300; s.hatT = 0; s.hatDur = 600 / 620.f; s.hatY = .01f; } }
    else if (p >= 4) s.arm[p - 4] = 0;
    else if (p == 1) { s.shiver = 0; puffs(s.x, s.y - 85 * s.k, 42 * s.k, 26, 95, fl); cloud(s.x, s.y - 80 * s.k, 40 * s.k, 4, 25); }
}
static void drawHat(float k = 1) {                                              // начало координат - низ тульи
    C b = lit(rgb(34, 38, 44)), hi = lit(rgb(58, 64, 74)), r = lit(rgb(196, 40, 44)); (void)k;
    rect(-21, -42, 21, 0, hi, b); rect(-21, -12, 21, -3, r, r); line(-31, 1, 31, 1, 7, 7, b); rect(-17, -40, -12, -14, fade(rgb(120, 130, 146), .35f), fade(rgb(120, 130, 146), .1f));
}
static void drawCarrot(float g) {                                               // от основания вправо
    C a = lit(rgb(244, 140, 48)), b = lit(rgb(214, 104, 30)); disc(1, 2.5f, 4, 5.6f, a); poly3(1, -3, 32 * g + 1, 6, 1, 3.5f, a); poly3(1, 3.5f, 32 * g + 1, 6, 1, 8, b);
    if (g > .7f) { line(9, 0, 10, 3, 1.2f, 1.2f, b, false); line(17, 3, 17.6f, 5, 1.1f, 1.1f, b, false); }
}
static void drawStick(float side, float g) {                                    // от плеча
    C c = lit(rgb(92, 62, 44)); if (g <= 0) return; float a = sat(g * 1.6f), f = sat(g * 2.5f - 1.5f);
    line(0, 0, side * 40 * a, -28 * a, 6, 4.4f, c); if (f > 0) { line(side * 40, -28, side * (40 + 12 * f), -28 + 4 * f, 4, 2.6f, c); line(side * 40, -28, side * (40 + 6 * f), -28 - 16 * f, 4, 2.6f, c); }
}
static void drawScarf(float p, bool front, float sway) {                        // лента по спирали вокруг шеи; начало координат - центр шеи
    const float TURN = 1.32f * 2 * PI, L1 = .72f; const int N = 60; float x0 = 0, y0 = 0; C hi = lit(rgb(206, 44, 48)), lo = lit(rgb(138, 24, 30));
    float w = std::min(p / L1, 1.f), a0 = -PI / 2;                              // сначала витки, потом свисает конец
    for (int i = 0; i <= N; i++) {
        float t = i / (float)N * w, a = a0 + t * TURN; float x = cosf(a) * 27, y = sinf(a) * 5 - 3 + t * 5; bool f = sinf(a) > -.05f;
        if (i && f == front && w > 0) { C c = front ? mixc(hi, lo, .35f * sat(fabsf(x) / 27 - .55f) * 2) : lo; line(x0, y0, x, y, 14, 14, c, false); if (i == N || i == 1) disc(x, y, 7, 7, c); }
        x0 = x; y0 = y;
    }
    if (!front) { if (p > 0 && p < L1) { float q = sat(p / .15f); line(-8, -4, -46 * q, -22 * q + 6 * sinf((float)T * 14), 13, 11, lo); } return; }
    float q = sat((p - L1) / (1 - L1)); if (p < L1) { float e = sinf(PI * sat(p / L1)); if (sinf(a0 + w * TURN) > 0) line(x0, y0, x0 - sinf(a0 + w * TURN) * 26 * e, y0 + 8 * sinf((float)T * 16), 13, 11, hi); return; }
    float px = x0, py = y0; C tc = lit(rgb(178, 34, 40));
    for (int i = 1; i <= 10; i++) { float t = i / 10.f * q, x = x0 + sway * t * t * 18 + sinf((float)T * 2.2f + t * 3) * 1.6f * t, y = y0 + 44 * t; line(px, py, x, y, 14, 14.6f, tc, false); px = x; py = y; }
    if (q > .9f) for (int i = -2; i <= 2; i++) line(px + i * 3, py - 1, px + i * 3.3f + sway * 2, py + 6, 1.6f, 1.2f, hi, false);
}
static void drawMan(Snowman& s) {
    float k = s.k, t = s.t; C sn = snowC(); const float R[3] = { 54, 40, 28 }, Y[3] = { -32, -96, -143 };
    float r[3], x[3], y[3]; for (int i = 0; i < 3; i++) { r[i] = R[i] * k; x[i] = s.x; y[i] = s.y + Y[i] * k; }
    float eyes = 1, carrot = elastic(s.carrot), hat = 0, hatRot = 0, scarf = 1, arms = 1; bool hatOn = true;
    if (s.carrot <= 0) carrot = 0;
    if (t < 99) {
        float ry[3], g0 = BH - surf(s.x) + 4; ry[0] = g0 - s.br[0] * .88f; ry[1] = ry[0] - s.br[0] * .8f - s.br[1] * .8f; ry[2] = ry[1] - s.br[1] * .8f - s.br[2] * .8f;
        if (t < 2) {
            for (int i = 0; i < 3; i++) {
                float a = i == 0 ? sat(t / .35f) : sat((t - (i == 1 ? .3f : .95f)) / .65f), e = a * a * (3 - 2 * a), gy = BH - surf(s.bx[i]) - s.br[i] * .84f;
                x[i] = mix(s.bx[i], s.x, e); y[i] = mix(gy, ry[i], e) - (i ? sinf(PI * a) * 110 : 0); r[i] = s.br[i];
                if (i && a > 0 && a < 1) r[i] *= 1 + .06f * sinf(a * 12);
            }
            float sh = smooth(1.55f, 2, t) * 3.2f; for (int i = 0; i < 3; i++) { x[i] += sinf(t * 70 + i * 2) * sh; y[i] += cosf(t * 83 + i) * sh * .5f; }
            for (int i = 0; i < 3; i++) snowball(x[i], y[i], r[i], (x[i] - s.bx[i]) / std::max(4.f, r[i]) + i, sn);
            return;
        }
        float q = t - 2, e = elastic(q / .7f); for (int i = 0; i < 3; i++) { r[i] = mix(s.br[i], r[i], e); y[i] = mix(ry[i], y[i], e); }
        if (q < .35f) glow(s.x, s.y - 85 * k, 190 * k * (1 + q * 3), fade(rgb(255, 250, 235), .9f * (1 - q / .35f)), 1.6f);
        eyes = sat((t - 2.5f) / .5f); carrot = t < 2.95f ? 0 : elastic((t - 2.95f) / .6f);
        float f = (t - 3.4f) / .45f; hatOn = f > 0; hat = f < 1 ? (1 - f * f) * 330 : fabsf(sinf((f - 1) * 4.2f)) * 20 * expf(-(f - 1) * 1.8f); hatRot = f < 1 ? (1 - f) * -.9f : .12f * sinf(f * 9) * expf(-(f - 1) * 2);
        scarf = sat((t - 4.05f) / 1.25f); scarf = scarf * scarf * (3 - 2 * scarf); arms = t < 5.3f ? 0 : elastic((t - 5.3f) / .7f);
    } else if (s.hatY > 0) { hat = s.hatY; float p = sat(s.hatT / s.hatDur); hatRot = 2 * PI * p * p * (3 - 2 * p); }
    float sh = s.shiver < .7f ? sinf(s.shiver * 62) * 2.4f * (1 - s.shiver / .7f) : 0; float sway = clampf(wind, -1.6f, 1.6f);
    disc(s.x, s.y - 1, 58 * k, 9 * k, fade(rgb(70, 96, 118), .32f), 1);
    auto shX = [&](float yy) { return sh * sat((s.y - yy) / (150 * k)); };
    for (int i = 0; i < 2; i++) { float side = i ? 1.f : -1.f, a = s.arm[i] < 1.7f && t >= 99 ? -side * (.42f * sinf(PI * sat(s.arm[i] / 1.7f)) + .34f * sinf(s.arm[i] * 13) * (1 - s.arm[i] / 1.7f)) : sway * .03f * sinf((float)T * 3 + i); Tf m(place(s.x + side * 34 * k + sh, s.y - 84 * k, a, k, k)); drawStick(side, arms); }
    snowball(x[0], y[0], r[0], 0, sn); snowball(x[1] + shX(y[1]), y[1], r[1], 1, sn);
    { Tf m(place(s.x + sh, s.y - 118 * k, 0, k, k)); if (scarf > 0) drawScarf(scarf, false, sway); }
    snowball(x[2] + sh, y[2], r[2], 2, sn);
    Tf m(place(s.x, s.y, 0, k, k)); C dk = lit(rgb(28, 32, 38));
    float ys[3] = { -52, -74, -96 }; for (int i = 0; i < 3; i++) { float e = elastic(sat(eyes * 2 - i * .25f)); if (eyes > .12f * i) { disc(shX(s.y + ys[i] * k), ys[i], 4 * e, 4 * e, dk); disc(shX(s.y + ys[i] * k) - 1.3f, ys[i] - 1.4f, 1.1f * e, 1.1f * e, fade(WHITE, .55f)); } }
    Tf n(move(sh / k, 0));
    float bl = s.blinkT < .16f ? fabsf(s.blinkT / .08f - 1) : 1; float ee = elastic(eyes);
    for (float ex : { -9.f, 11.f }) if (eyes > 0) { float px = ex + s.look * 1.6f; if (bl > .25f) { disc(px, -153.5f, 3.6f * ee, 3.6f * ee * bl, dk); disc(px - 1, -154.8f, 1.1f * ee, 1.1f * ee * bl, fade(WHITE, .85f)); } else line(px - 4, -153, px + 4, -153, 2, 2, dk); }
    if (eyes > .5f) for (int i = 0; i < 5; i++) { float a = mix(2.45f, .7f, i / 4.f); disc(1 + cosf(a) * 13, -143 + sinf(a) * 13 + 1, 1.5f, 1.5f, dk); }
    if (carrot > 0) { Tf c(place(2, -144, 0, carrot, carrot)); drawCarrot(1); }
    { Tf c(move(0, -118)); if (scarf > 0) drawScarf(scarf, true, sway); }
    if (hatOn) { Tf c(place(0, -163 - hat, hatRot, 1, 1)); drawHat(); }
}
static void drawDebris(const Debris& d) {
    float a = sat(d.life); C dk = lit(rgb(28, 32, 38));
    if (d.kind == D_BALL) { snowball(d.x, d.y, d.k, d.rot, fade(snowC(), a)); return; }
    float s = d.k * (.4f + .6f * a); Tf m(place(d.x, d.y, d.rot, s, s));
    if (d.kind == D_HAT) { Tf o(move(0, 18)); drawHat(); } else if (d.kind == D_CARROT) { Tf o(move(-16, -3)); drawCarrot(1); }
    else if (d.kind == D_STICK) { Tf o(move(-22, 12)); drawStick(1, 1); } else if (d.kind == D_DOT) disc(0, 0, 4, 4, dk);
    else { C c = lit(rgb(196, 40, 44)); float px = -40, py = 0; for (int i = 1; i <= 14; i++) { float x = -40 + i * 5.8f, y = sinf(i * .7f + (float)T * 5) * 6; line(px, py, x, y, 13, 13, c, false); px = x; py = y; } }
}

// ---------------------------------------------------------------- домики
static void roofPt(const House& h, int side, float u, float& x, float& y) { float e = h.y - h.h + h.ov * .8f + h.dn - h.th * .55f, r = h.y - h.h - h.rh - h.th * 1.1f + h.dn; x = h.x + (side ? 1 : -1) * u * (h.w / 2 + h.ov); y = mix(r, e, u); }
static float pileX(const House& h, int i) { float a = h.w / 2 + h.ov + 62; return h.x - a + 2 * a * i / 80.f; }
static void pileAdd(House& h, float x, float area) { for (int i = 0; i < 81; i++) { float d = (pileX(h, i) - x) / 22; if (fabsf(d) < 3) h.pile[i] = std::min(34.f, h.pile[i] + area / (22 * 2.5066f) * expf(-d * d / 2)); } }
static float roofLen(const House& h) { return sqrtf(powf(h.w / 2 + h.ov, 2) + powf(h.rh + h.ov * .8f + h.th * .55f, 2)); }
static void houseInit(House& h, int n) {
    h.h = h.w * .52f; h.rh = h.w * .46f; h.ov = h.w * .10f; h.th = h.w * .11f; h.seed = n * 17.3f + 4; h.next = rf(1, 6); h.attic = rf(15, 50); h.cat = rf(20, 70);
    for (int s = 0; s < 2; s++) for (int i = 0; i < 25; i++) h.T[s][i] = h.th * .80f * (.9f + .2f * vnoise(i * .35f + s * 9 + h.seed));
    for (int i = 0; i < 81; i++) { float x = pileX(h, i), u = (x - h.x) / (h.w / 2), e = sat((1.42f - fabsf(u)) / .35f), door = smooth(.14f, .34f, fabsf(u)); e = e * e * (3 - 2 * e); h.base[i] = e * (3 + door * (7 + 9 * vnoise(i * .16f + h.seed) + 4 * vnoise(i * .45f + h.seed * 2))); }
}
static void houseStep(House& h, float dt) {
    h.jig += dt; float L = roofLen(h), dx = L / 24;
    bool last = h.clicks >= 5; float want = h.todo > 0 ? (last ? 230.f : 46.f) : 0; h.vel += (want - h.vel) * std::min(1.f, dt * (last ? 2.2f : 5));
    if (h.vel > .5f) {
        h.todo -= h.vel * dt; float sh = h.vel * dt / dx;
        for (int s = 0; s < 2; s++) {
            float out = h.T[s][24] * h.vel * dt; h.spill[s] += out;
            for (int i = 24; i >= 0; i--) { float p = i - sh; int a = (int)floorf(p); float f = p - a, v0 = a < 0 ? 0 : h.T[s][a], v1 = a + 1 < 0 ? 0 : h.T[s][std::min(24, a + 1)]; h.T[s][i] = mix(v0, v1, f); }
            float ex, ey; roofPt(h, s, 1, ex, ey); float d = s ? 1.f : -1.f;
            while (h.spill[s] > 16) { h.spill[s] -= 16; size_t n = parts.size(); part(P_CHUNK, ex + rf(-5, 5), ey - rf(0, 8), d * (h.vel * .35f + rf(0, 26)), rf(0, 30), rf(2, 4.6f), 4, 520, WHITE); if (parts.size() > n) { parts.back().m = 9.5f; parts.back().own = (int)(&h - houses.data()); } }
        }
        if (h.todo <= 0 && last) { h.slid = true; h.clicks = 0; for (auto& r : h.T) for (float& v : r) v = 0; dirty = true; }
    }
    if (snowOn && !h.slid && h.vel < 1) for (int s = 0; s < 2; s++) for (int i = 0; i < 25; i++) { float c = h.th * .85f * (.85f + .3f * vnoise(i * .35f + s * 9 + h.seed)); if (h.T[s][i] < c) h.T[s][i] = std::min(c, h.T[s][i] + .045f * dt); }
    // жильцы: идут от стены к стене, видно их только в окнах
    h.next -= dt; if (h.next <= 0 && h.who.size() < 3) { float d = rf(0, 1) < .5f ? -1.f : 1.f; int t = ri(0, 3); if (t == 3) t = 2; Walker w{ t, -d * .43f, d, rf(.075f, .12f) * (t == 2 ? 1.35f : 1), rf(0, 6), 0, 9, 0, false }; if (rf(0, 1) < (t == 2 ? .75f : .4f)) w.stopAt = rf(0, 1) < .5f ? -.27f : .27f; h.who.push_back(w); h.next = rf(5, 20); }
    for (size_t i = 0; i < h.who.size();) { Walker& w = h.who[i]; if (w.stopAt < 1 && !w.stopped && (w.stopAt - w.x) * w.dir <= 0) { w.stopped = true; w.hold = rf(2.5f, 6); w.x = w.stopAt; } if (w.hold > 0) { w.hold -= dt; w.jump += dt; if (w.hold <= 0 && rf(0, 1) < .3f) w.dir = -w.dir; } else { w.x += w.dir * w.v * dt; w.phase += dt * 8; } if (fabsf(w.x) > .44f) h.who.erase(h.who.begin() + i); else i++; }
    h.attic -= dt; if (h.attic <= 0) { h.attic = rf(35, 100); h.atticT = 0; } h.atticT += dt; h.cat -= dt; if (h.cat <= 0) { h.cat = rf(60, 150); h.catT = 0; } h.catT += dt;
}
static void houseClick(House& h) {
    h.jig = 0; float s = 0; for (auto& r : h.T) for (float v : r) s += v; if (h.slid || s < 30) return;
    if (h.todo > 0 && h.clicks >= 5) return; h.clicks++; h.todo += h.clicks >= 5 ? roofLen(h) * 1.5f : roofLen(h) * .12f;
    for (int i = 0; i < 10; i++) { float x, y; roofPt(h, ri(0, 1), rf(0, 1), x, y); part(P_PUFF, x, y - 8, rf(-30, 30), rf(-50, 0), rf(1, 2.4f), rf(.5f, 1.1f), 260, WHITE, h.y); }
}
static void person(const House& h, float x, float cy, int type, float bob, float up, C c) {      // 0 мужчина, 1 женщина, 2 ребёнок
    float w = h.w, k = type == 2 ? .74f : type == 1 ? .94f : 1, hy = cy - .038f * w + (type == 2 ? .058f * w : type == 1 ? .012f * w : 0) + bob, r = .031f * w * (type == 2 ? .9f : 1);
    disc(x, hy, r, r * 1.12f, c); if (type == 1) { disc(x, hy - r * .1f, r * 1.22f, r * 1.25f, c); disc(x, hy - r * 1.35f, r * .5f, r * .5f, c); } if (type == 2) disc(x, hy - r * 1.25f, r * .42f, r * .42f, c);
    float sy = hy + r * 1.9f; disc(x, sy + r * .5f, .05f * w * k, r * 1.1f, c); rect(x - .05f * w * k, sy + r * .4f, x + .05f * w * k, cy + .19f * w, c, c);
    if (up > 0) for (float s : { -1.f, 1.f }) line(x + s * .042f * w * k, sy + r * .4f, x + s * .068f * w * k, sy + r * .4f - up * r * 2.3f, r * .7f, r * .5f, c);
}
static void drawHouse(House& h, int n) {
    float J = h.jig < .6f ? sinf(h.jig * 40) * 1.5f * (1 - h.jig / .6f) / (h.h + h.rh) : 0; Tf m(skewAt(h.y, -J));
    float fl = 1 + .035f * sinf((float)T * 7 + h.seed) * sinf((float)T * 2.7f + n); C wa = mixc(rgb((int)(255 * fl > 255 ? 255 : 255 * fl), (int)(208 * fl), (int)(118 * fl)), rgb(150, 176, 190), env.D * .72f), wb = mixc(rgb(255, 186, 92), rgb(120, 146, 162), env.D * .72f);
    float cy = h.y - h.h * .52f, ay = h.y - h.h - h.rh * .32f; C dk = mixc(rgb(78, 42, 28, .88f), rgb(44, 50, 60, .80f), env.D);
    for (float s : { -1.f, 1.f }) rect(h.x + s * h.w * .27f - h.w * .10f, cy - h.h * .21f, h.x + s * h.w * .27f + h.w * .10f, cy + h.h * .21f, wa, wb);
    rect(h.x - h.w * .07f, ay - h.w * .07f, h.x + h.w * .07f, ay + h.w * .07f, wa, wb);
    for (auto& w : h.who) { bool st = w.hold > 0; float hop = st && w.type == 2 ? fabsf(sinf(w.jump * 5.5f)) * .042f * h.w : 0; person(h, h.x + w.x * h.w, cy, w.type, (st ? 0 : -fabsf(sinf(w.phase)) * .006f * h.w) - hop, st && w.type == 2 ? hop / (.042f * h.w) : st && w.type == 1 ? sat(sinf(w.jump * 2)) * .7f : 0, dk); }
    if (h.atticT < 6) { float u = smooth(0, .8f, h.atticT) * (1 - smooth(5, 6, h.atticT)); float r = .026f * h.w, y = ay + .06f * h.w - u * .058f * h.w; disc(h.x, y, r, r * 1.1f, dk); disc(h.x, y + r * 2.2f, r * 1.5f, r * 1.4f, dk); float a = sinf(h.atticT * 9) * .5f; line(h.x + r * 1.2f, y + r * 1.8f, h.x + r * (1.9f + a * .6f), y - r * .7f, r * .6f, r * .5f, dk); }
    if (h.catT < 24) { float u = smooth(0, 1, h.catT) * (1 - smooth(23, 24, h.catT)), r = .021f * h.w, x = h.x + h.w * (.27f + .045f), y = cy + h.h * .2f - r * 1.2f + (1 - u) * r * 6; disc(x, y, r * 1.1f, r * 1.7f, dk); disc(x, y - r * 2.1f, r, r * .92f, dk); poly3(x - r, y - r * 2.3f, x - r * .75f, y - r * 3.6f, x - r * .1f, y - r * 2.8f, dk); poly3(x + r, y - r * 2.3f, x + r * .75f, y - r * 3.6f, x + r * .1f, y - r * 2.8f, dk); float a = sinf((float)T * 2.2f) * .6f; line(x + r, y + r, x + r * 2.4f, y + r * (.2f + a), r * .5f, r * .4f, dk); }
    sprite(spr["house" + std::to_string(n)], grade(1.28f, 1.28f, 1.30f, .02f));
    float N = env.night; for (float s : { -1.f, 1.f }) glow(h.x + s * h.w * .27f, cy, h.w * .36f, fade(rgb(255, 160, 60), .55f * N * fl), 2); glow(h.x, ay, h.w * .22f, fade(rgb(255, 160, 60), .5f * N * fl), 2);
    // снег на крыше: лента вдоль ската, концы скруглены
    C top = snowC(), bot = snowC(.55f);
    for (int s = 0; s < 2; s++) { V pa{}, pb{}, pm{}; for (int i = 0; i < 25; i++) { float u = i / 24.f, x, y; roofPt(h, s, u, x, y); float t = h.T[s][i], e = u > .9f ? sqrtf(std::max(0.f, 1 - powf((u - .9f) / .1f, 2))) : 1; t *= mix(.45f, 1, e); float lip = std::min(t * .28f, 3.5f); V a = sv(x, y - t, top), c = sv(x, y - t * .35f, mixc(top, bot, .35f)), b = sv(x, y + lip, bot); need(-1); if (i && (t > .25f || h.T[s][i - 1] > .25f)) { quad4(pa, a, pm, c); quad4(pm, c, pb, b); } pa = a; pb = b; pm = c; }
        float x, y; roofPt(h, s, 1, x, y); float r = h.T[s][24] * .36f; if (r > .6f) disc(x, y - r * .45f, r * .9f, r, mixc(top, bot, .3f)); }
    for (size_t i = 0; i < h.li.size(); i++) { auto& l = h.li[i]; float b = .45f + .55f * powf(.5f + .5f * sinf((float)T * 2.1f + i * 2.4f + h.seed), 1.5f); disc(l.x, l.y, l.r, l.r, mixc(mul(l.c, { .55f, .55f, .55f, 1 }), mixc(l.c, WHITE, .4f), b)); glow(l.x, l.y, 15, fade(l.c, .75f * b * (.35f + .65f * N)), 2); }
}
static void drawPiles(House& h) {                                               // сугробы у стен: постоянные и съехавшие с крыши
    float N = env.night; glowE(h.x, h.y + 8, h.w * .85f, 40, fade(rgb(120, 70, 26), .8f * N), 1.6f); C a = mul(snowC(.12f), grade(1, 1, 1).g), b = mul(rgb(158, 184, 190), grade(1.45f, 1.30f, 1.28f).g); a.a = 1; b.a = 1; V pa{}, pb{};
    for (int i = 0; i < 81; i++) { float x = pileX(h, i), t = h.base[i] + h.pile[i], g = mix(h.y, hillAt(1, x) + 16, sat((fabsf(x - h.x) - h.w / 2) / 40)); C bb = b; bb.a = 0; V p = sv(x, g - t, a), q = sv(x, g + 5 + t * .25f, mixc(b, bb, 1)); V mm = sv(x, g + 1, b); static V pm; need(-1); if (i && t + h.base[i - 1] + h.pile[i - 1] > .3f) { quad4(pa, p, pm, mm); quad4(pm, mm, pb, q); } pa = p; pb = q; pm = mm; }
}
static void drawSmoke(const House& h) {
    float cx = h.x + h.w * .24f, y0 = h.y - h.h - h.rh * 1.0f; C c = mixc(rgb(205, 215, 218), rgb(236, 240, 244), env.D);
    for (int i = 0; i < 30; i++) { float p = fmodf((float)T * .085f + i / 30.f, 1), j = hash1(i + h.seed); float x = cx + (sinf(p * 5 + h.seed + (float)T * .45f) * 15 + sinf(p * 13 - (float)T * .8f + j * 3) * 5) * p + p * 26 + wind * 120 * powf(p, 1.4f), y = y0 - p * 185 * (1 - .22f * sat(fabsf(wind)) * p); float r = 6 + 28 * p + 5 * j; disc(x, y, r, r, fade(c, .30f * (1 - p) * smooth(0, .12f, p)), 1); }
}

// ---------------------------------------------------------------- ёлка, подарки
static void treeWarp(float x, float y, float& ox, float& oy) {
    float u = sat((ty - y) / th); ox = wind * 5.5f * u * u * (1 + .35f * sinf((float)T * 2.3f + u * 2)) + wind * .8f * sinf((float)T * 5 + y * .05f + x * .03f); oy = 0;
    for (auto& w : wigs) { float d2 = (x - w.x) * (x - w.x) + (y - w.y) * (y - w.y), g = expf(-d2 / (2 * 40 * 40)) * w.amp * expf(-2.4f * w.t) * sinf(w.t * 17); ox += g * .45f; oy += g; }
}
static void drawTree() {
    const Sprite& s = spr["tree"]; Grade k = grade(1.32f, 1.22f, 1.24f, .02f); need(s.tex); const int NX = 18, NY = 26; static V g[NY + 1][NX + 1];
    for (int j = 0; j <= NY; j++) for (int i = 0; i <= NX; i++) { float u = i / (float)NX, v = j / (float)NY, x = s.x + s.w * u, y = s.y + s.h * v, ox, oy; treeWarp(x, y, ox, oy); g[j][i] = vtx(x + ox, y + oy, u, v, k.g, 0, k.l.r, k.l.g, k.l.b); }
    for (int j = 0; j < NY; j++) for (int i = 0; i < NX; i++) quad4(g[j][i], g[j][i + 1], g[j + 1][i], g[j + 1][i + 1]);
    float N = .4f + .6f * env.night;
    for (size_t i = 0; i < treeLi.size(); i++) { auto& l = treeLi[i]; float ox, oy, b = .30f + .70f * powf(.5f + .5f * sinf((float)T * (1.5f + .9f * hash1((float)i)) + hash1(i + 7.f) * 6.28f), 1.4f); treeWarp(l.x, l.y, ox, oy); float x = l.x + ox, y = l.y + oy; disc(x, y, l.r, l.r, mixc(mul(l.c, { .6f, .6f, .6f, 1 }), mixc(l.c, WHITE, .6f), b)); glow(x, y, 30, fade(l.c, .85f * b * N), 2); }
    float ox, oy; treeWarp(tx, ty - th, ox, oy); float p = .5f + .5f * sinf((float)T * 1.9f), q = powf(.5f + .5f * sinf((float)T * 3.7f + 1), 6), sx = tx + ox, sy = ty - th - 6 + oy;
    glow(sx, sy, 120 + 26 * p, fade(rgb(255, 180, 70), (.42f + .30f * p) * N), 2.2f);
    { Tf m(place(sx, sy + 26, starA, 1, 1)); star5(0, -26, 36 * (1 + .03f * p), 0, lit(rgb(255, 196, 60))); star5(0, -26, 25 * (1 + .03f * p), 0, mixc(rgb(255, 232, 150), rgb(255, 252, 226), p)); }
    float R = 40 + 46 * q; C w = fade(rgb(255, 240, 200), .30f + .5f * q); for (int i = 0; i < 4; i++) { float a = i * PI / 2 + starA; addLine(sx, sy, sx + cosf(a) * R, sy + sinf(a) * R, 5, w); }
}
static void drawSquirrel(const Squirrel& s) {
    float in = elastic(s.t / .5f) * (1 - smooth(4.1f, 4.4f, s.t)), ox, oy; treeWarp(s.x, s.y, ox, oy); Grade k = grade(1.2f, 1.2f, 1.2f, .02f); float f = s.flip ? -1.f : 1.f, nib = s.t > 1 && s.t < 3.8f ? sinf(s.t * 24) * .8f : 0;
    Tf m(place(s.x + ox, s.y + oy + 14, 0, f * .82f, .82f)); { Tf up(move(0, (1 - in) * 48));
        if (in > .05f) { Sprite t = spr["sqtail"], b = spr["sqbody"]; { Tf r(place(-12, -4, sinf(s.t * 4.5f) * .14f - .05f, in, in)); t.x = -24; t.y = -46; sprite(t, k); } Tf r(place(0, 0, 0, in, in)); b.x = -20; b.y = -52 + nib * .5f; sprite(b, k); if (fmodf(s.t, 1.7f) > 1.58f) disc(8.8f, -37 + nib * .5f, 3, 3, lit(rgb(190, 98, 44))); } }
    Sprite t = spr["tuft"]; float g = elastic(s.t / .3f) * (1 - smooth(4.3f, 4.6f, s.t)); Tf r(place(0, 8, 0, g, g)); t.x = -36; t.y = -24; if (g > .05f) sprite(t, k);
}
static void drawGift(Gift& g, int i) {
    Grade k = grade(1.10f, 1.10f, 1.12f, .02f); string n = std::to_string(i); float top = g.y - g.h, sk = g.jig < .5f ? sinf(g.jig * 38) * .055f * (1 - g.jig / .5f) : 0, t = g.open; float strain = g.done ? 0 : g.clicks * .004f * sinf((float)T * 30); Tf m(skewAt(g.y, -(sk + strain)));
    auto toy = [&](float x, float y, float s, float r) { Sprite p = spr["toy" + std::to_string(g.toy)]; p.x = -24; p.y = -48; Tf q(place(x, y, r, s, s)); sprite(p, k); };
    float lift = 0, side = 0, rot = 0;
    if (t >= 0) { float a = smooth(0, .35f, t) * (1 - smooth(1.25f, 1.6f, t)); lift = a * 78; side = a * (g.w * .55f); rot = a * .55f + a * .1f * sinf(t * 9); }
    if (t >= 0 && t < 2.3f) { float up = smooth(.25f, .8f, t), dn = sat((t - 1.65f) / .3f); float y0 = g.y - 6, y1 = top - 52, y2 = top - 12; float y = mix(y0, y1, up); y = mix(y, y2, dn * dn); if (t > .2f && dn < 1) toy(g.x, y, .55f + .45f * up, sinf(t * 7) * .12f * up); }
    sprite(spr["box" + n], k); if (t >= 0 && t < 1.7f) glowE(g.x, top, g.w * .7f, 46, fade(rgb(255, 220, 130), .7f * smooth(0, .3f, t) * (1 - smooth(1.2f, 1.6f, t))), 1.6f);
    { Tf q(place(g.x + side, top - lift, rot, 1, 1)); Tf o(move(-g.x, -top)); sprite(spr["lid" + n], k); }
    if (g.done || t >= 1.95f) { float h = g.hop < .6f ? fabsf(sinf(g.hop * 10)) * 10 * (1 - g.hop / .6f) : 0; toy(g.x, top - 12 - h, 1, g.jig < .5f ? sinf(g.jig * 30) * .1f : 0); }
}
static void giftClick(Gift& g) {
    g.jig = 0; g.hop = 0; if (g.done || g.open >= 0) return; g.clicks = g.clickT > 0 ? g.clicks + 1 : 1; g.clickT = 1.6f; if (g.clicks < 5) return;
    static int bag = ri(0, 7); g.toy = bag; bag = (bag + ri(1, 6)) % 8; g.open = 0; g.conf = false;
}
static void giftStep(Gift& g, float dt) {
    g.jig += dt; g.hop += dt; if (g.clickT > 0 && (g.clickT -= dt) <= 0 && g.open < 0) g.clicks = 0; if (g.open < 0 || g.done) return; g.open += dt;
    if (!g.conf && g.open > .16f) { g.conf = true; static const C cs[] = { rgb(255, 84, 76), rgb(255, 210, 90), rgb(96, 220, 130), rgb(96, 180, 255), rgb(255, 130, 205), rgb(250, 250, 250) }; for (int i = 0; i < 90; i++) { float a = -PI / 2 + rf(-.75f, .75f), v = rf(180, 640); part(P_CONF, g.x + rf(-g.w, g.w) * .3f, g.y - g.h, cosf(a) * v, sinf(a) * v, rf(3, 6), rf(1.6f, 3.2f), 420, cs[ri(0, 5)], g.y + rf(-6, 18)); } }
    if (g.open > 2.3f) { g.done = true; g.open = -1; g.hop = .3f; }
}

// ---------------------------------------------------------------- на что нажали
enum { H_NONE, H_MAN, H_BALL, H_BGS, H_GIFT, H_STAR, H_TREE, H_HOUSE, H_BODY, H_HARE };
struct Hit { int t = 0, i = 0, p = 0; };
static Hit hitTest(float x, float y) {
    for (int i = (int)men.size() - 1; i >= 0; i--) if (int p = manHit(men[i], x, y)) return { H_MAN, i, p };
    for (int i = 0; i < (int)balls.size(); i++) if (hypotf(x - balls[i].x, y - ballY(balls[i])) < balls[i].r + 2) return { H_BALL, i, 0 };
    if (y > BH - surf(x)) return {};
    for (int i = (int)gifts.size() - 1; i >= 0; i--) { auto& g = gifts[i]; float t = g.y - g.h - (g.done ? 58 : 20); if (fabsf(x - g.x) < g.w / 2 + 4 && y > t && y < g.y) return { H_GIFT, i, 0 }; }
    if (int p = manHit(bgs, x, y)) return { H_BGS, 0, p };
    if (hypotf(x - tx, y - (ty - th - 6)) < 36) return { H_STAR, 0, 0 };
    float hw = treeHalf(y); if (y > ty - th + 14 && y < ty - 24 && fabsf(x - tx) < hw + 6) return { H_TREE, 0, fabsf(x - tx) > hw * .58f };
    if (hareX >= 0 && hypotf(x - hareX, y - (hillAt(1, hareX) + 50)) < 24) return { H_HARE, 0, 0 };
    for (int i = 0; i < (int)houses.size(); i++) { auto& h = houses[i]; float t = h.y - h.h; if (fabsf(x - h.x) < h.w / 2 && y < h.y && y > t) return { H_HOUSE, i, 0 }; if (y <= t + 8 && y > t - h.rh - h.th * 2 && fabsf(x - h.x) < (h.w / 2 + h.ov) * (1 - (t - y) / (h.rh + h.th * 1.6f)) + 4) return { H_HOUSE, i, 0 }; }
    if (y < BH * .74f && hypotf(x - sky.x, y - sky.y) < (sky.sun ? 60 : 50)) return { H_BODY, 0, 0 }; return {};
}
static void click(const Hit& h, float x, float y) {
    if (h.t == H_MAN) manClick(men[h.i], h.p); else if (h.t == H_BGS) manClick(bgs, h.p); else if (h.t == H_GIFT) giftClick(gifts[h.i]); else if (h.t == H_HOUSE) houseClick(houses[h.i]); else if (h.t == H_HARE) hareRun = 3;
    else if (h.t == H_STAR) { starV += (x < tx ? 1.f : -1.f) * 5.5f; for (int i = 0; i < 12; i++) part(P_SPARK, tx + rf(-20, 20), ty - th - 6 + rf(-20, 20), rf(-70, 70), rf(-90, 20), rf(3, 7), rf(.5f, 1.1f), 90, rgb(255, 220, 130)); }
    else if (h.t == H_TREE) {
        if (!h.p && sqs.size() < 3) { bool near_ = false; for (auto& s : sqs) if (hypotf(s.x - x, s.y - y) < 50) near_ = true; if (!near_) sqs.push_back({ x, y, 0, rf(0, 1) < .5f }); wigs.push_back({ x, y, 0, 4 }); } else wigs.push_back({ x, y, 0, 13 });
        for (int i = 0; i < 9; i++) part(P_PUFF, x + rf(-22, 22), y + rf(-6, 8), rf(-20, 20), rf(-20, 20), rf(1, 2.4f), rf(.6f, 1.4f), 170, WHITE, ty + 20);
    }
}

// ---------------------------------------------------------------- снежные комья: катаются мышью, оставили в покое - лежат
static bool testLmb = false;
static bool lmbDown() { return headless ? testLmb : (GetAsyncKeyState(GetSystemMetrics(SM_SWAPBUTTON) ? VK_RBUTTON : VK_LBUTTON) & 0x8000) != 0; }
static void ballsStep(float dt, float cx, float cy, bool freeCur) {
    if (curX < 0) { curX = cx; curY = cy; } mvx = (cx - curX) / dt; float mvy = (cy - curY) / dt, sp = hypotf(mvx, mvy); curSp += (sp - curSp) * std::min(1.f, dt * 14); bool moved = fabsf(cx - curX) > .3f; idle = sp > 14 ? 0 : idle + dt;
    if (freeCur && sp > 3200 && hypotf(cx - curX, cy - curY) > 26) {           // резкий удар мышью
        auto near2 = [&](float x, float y, float r) { if (hypotf(curX - x, curY - y) < r) return false; float dx = cx - curX, dy = cy - curY, t = sat(((x - curX) * dx + (y - curY) * dy) / (dx * dx + dy * dy)); return hypotf(curX + dx * t - x, curY + dy * t - y) < r; };
        for (size_t i = 0; i < men.size();) if (men[i].t >= 99 && (near2(men[i].x, men[i].y - 40 * men[i].k, 48 * men[i].k) || near2(men[i].x, men[i].y - 125 * men[i].k, 38 * men[i].k))) { collapse(men[i]); men.erase(men.begin() + i); } else i++;
        if (bgs.shiver > .6f && near2(bgs.x, bgs.y - 85 * bgs.k, 55 * bgs.k)) manClick(bgs, 1);
        for (size_t i = 0; i < balls.size();) if ((int)i != held && near2(balls[i].x, ballY(balls[i]), balls[i].r)) { ballBurst(balls[i].x, ballY(balls[i]), balls[i].r); if (held > (int)i) held--; balls.erase(balls.begin() + i); dirty = true; } else i++;
    }
    // ком толкается, только пока мышь ведут по нему самому; дальше катится по инерции и встаёт. ЛКМ - взять и вести
    bool zone = freeCur && cy > BH - surf(cx) - 14;
    if (held >= 0) { Ball& o = balls[held]; if (!lmbDown()) { o.vx = clampf(o.vx, -800, 800); held = -1; dirty = true; } else o.vx = clampf((cx - o.x) * 12, -1500, 1500); }
    else if (freeCur && moved) {
        int over = -1; for (int i = 0; i < (int)balls.size(); i++) { Ball& o = balls[i]; float R = std::max(o.r + 5, 20.f), y = ballY(o); if (fabsf(cx - o.x) < R && cy > y - R && (cy > y || hypotf(cx - o.x, cy - y) < R)) over = i; }
        if (over >= 0) { Ball& o = balls[over]; if (sp > 14) o.vx += (clampf(mvx * (o.r < 14 ? 1.f : .92f), -850, 850) - o.vx) * std::min(1.f, dt * 18); rollT = 0; }
        else if (zone && curSp > 480) { rollT = std::min(rollT, 0.f); float got = scoop(std::min(cx, curX) - 24, std::max(cx, curX) + 24, std::min(.75f, 16 * dt), 0); int n = std::min(9, (int)ceilf(got / 14)); for (int i = 0; i < n; i++) driftPuff(cx + rf(-24, 24), BH - surf(cx) - rf(0, 12), clampf(mvx * .35f, -700, 700) + rf(-70, 70), -rf(60, 280), got * .55f / n); }
        else if (zone && curSp > 18) {
            rollT += dt; bool near_ = false; for (auto& b : balls) if (fabsf(b.x - cx) < b.r + 30) near_ = true; for (auto& s : men) if (fabsf(s.x - cx) < 60 * s.k) near_ = true;
            if (rollT > .18f && surf(cx) > 4 && !near_) { if (balls.size() >= 7) { auto m = std::min_element(balls.begin(), balls.end(), [](const Ball& a, const Ball& b) { return a.r < b.r; }); ballBurst(m->x, ballY(*m), m->r); balls.erase(m); } balls.push_back({ cx, 6, 0, clampf(mvx, -400, 400) }); rollT = 0; }
        }
    } else if (!zone) rollT = std::min(rollT, 0.f);
    curX = cx; curY = cy;
    for (int i = 0; i < (int)balls.size(); i++) { Ball& o = balls[i]; o.still += dt; if (o.vx != 0) { o.still = 0; float d = o.vx * dt; o.x += d; o.rot += d / o.r; float hw = std::max(9.f, o.r * .8f); if (o.r < 58) { float got = scoop(o.x - hw, o.x + hw, std::min(.6f, fabsf(d) / (hw + 8)), 1.5f); o.r = std::min(58.f, sqrtf(o.r * o.r + got * .9f / PI)); } float f = (90 + 1.5f * fabsf(o.vx)) * dt; o.vx = fabsf(o.vx) <= f ? 0 : o.vx - (o.vx > 0 ? f : -f); if (o.vx == 0) dirty = true; } if (i != held && (o.x < 0 || o.x > BW)) o.vx = o.x < 0 ? std::min(o.vx, -70.f) : std::max(o.vx, 70.f); }      // центр за краем - укатывается совсем
    for (size_t i = 0; i < balls.size();) if ((int)i != held && (balls[i].x < -balls[i].r - 4 || balls[i].x > BW + balls[i].r + 4)) { balls.erase(balls.begin() + i); if (held > (int)i) held--; dirty = true; } else i++;
    for (size_t i = 0; i < balls.size();) if ((int)i != held && balls[i].r < 9 && balls[i].still > 5) { deposit(balls[i].x, PI * balls[i].r * balls[i].r, 14); balls.erase(balls.begin() + i); if (held > (int)i) held--; } else i++;       // мелочь тает
    for (int a = 0; a < (int)balls.size(); a++) for (int b = a + 1; b < (int)balls.size(); b++) { Ball &p = balls[a], &q = balls[b]; float d = q.x - p.x, m = 2 * sqrtf(p.r * q.r) * .97f; if (fabsf(d) < m) { float s = d >= 0 ? 1.f : -1.f, e = (m - fabsf(d)) * std::min(1.f, dt * 14); if (a == held) { q.x += s * e; q.rot += s * e / q.r; } else if (b == held) { p.x -= s * e; p.rot -= s * e / p.r; } else { p.x -= s * e / 2; q.x += s * e / 2; float v = (p.vx + q.vx) / 2; p.vx = q.vx = v; } } }
    // три кома рядом, все разные - снеговик
    if (held < 0 && balls.size() >= 3 && men.size() < 4) {
        vector<int> o; for (int i = 0; i < (int)balls.size(); i++) if (balls[i].r >= 11 && balls[i].vx == 0 && balls[i].still > .5f) o.push_back(i); std::sort(o.begin(), o.end(), [](int a, int b) { return balls[a].x < balls[b].x; });
        for (size_t i = 0; i + 2 < o.size(); i++) {
            int t[3] = { o[i], o[i + 1], o[i + 2] }; auto gap = [&](int a, int b) { return balls[b].x - balls[a].x - balls[a].r - balls[b].r; }; if (gap(t[0], t[1]) > 36 || gap(t[1], t[2]) > 36) continue;
            std::sort(t, t + 3, [](int a, int b) { return balls[a].r > balls[b].r; }); if (balls[t[0]].r < balls[t[1]].r * 1.06f || balls[t[1]].r < balls[t[2]].r * 1.06f) continue;
            Snowman s{}; s.x = clampf(balls[t[0]].x, 95, BW - 95); s.y = BH - surf(s.x) + 7; s.k = clampf(balls[t[0]].r / 50, .42f, 1.1f); s.bg = false; s.t = 0; s.carrot = 1; for (int j = 0; j < 3; j++) { s.bx[j] = balls[t[j]].x; s.br[j] = balls[t[j]].r; }
            men.push_back(s); std::sort(t, t + 3); for (int j = 2; j >= 0; j--) balls.erase(balls.begin() + t[j]); break;
        }
    }
}

// ---------------------------------------------------------------- шаг мира
static void flakeNew(Flake& f, bool any) { float q = rf(0, 1); f.kind = q < .62f ? 0 : q < .88f ? 1 : q < .94f ? 2 : 3; f.back = f.kind < 2 && rf(0, 1) < .5f; f.r = f.kind == 0 ? rf(.9f, 1.7f) : f.kind == 1 ? rf(1.7f, 3) : f.kind == 2 ? rf(6, 11) : rf(6.5f, 10.5f); f.v = f.kind == 0 ? rf(24, 42) : f.kind == 1 ? rf(38, 62) : f.kind == 2 ? rf(70, 100) : rf(40, 60); f.ph = rf(0, 6.28f); f.a = f.kind == 2 ? rf(.10f, .24f) : rf(.45f, .95f); f.x = rf(-150, BW + 150); f.y = any ? rf(-20, BH) : rf(-40, -10); }
static void step(float dt) {
    T += dt; float t = (float)T; bodyStep(dt, false);
    gustT -= dt; if (gustT <= 0 && gustA < 0) { gustA = 0; gustDur = rf(3.5f, 8); gustStr = rf(.8f, 1.7f) * (rf(0, 1) < .5f ? -1 : 1); }
    float g = 0; if (gustA >= 0) { gustA += dt; float p = gustA / gustDur; if (p >= 1) { gustA = -1; gustT = rf(18, 65); } else g = powf(sinf(PI * p), 2) * gustStr * (.85f + .15f * sinf(t * 5)); }
    float w = .20f * sinf(t * .07f) + .14f * sinf(t * .19f + 1) + g; wind += (w - wind) * std::min(1.f, dt * 1.6f);
    if (snowOn && fabsf(wind) > .75f && rf(0, 1) < dt * 26) { bool lo = rf(0, 1) < .5f; float x = rf(0, BW), y = lo ? hillAt(2, x) + rf(0, 60) : hillAt(1, x) + rf(0, 30); part(P_CLOUD, x, y, wind * rf(150, 260), rf(-22, 4), rf(10, 26), rf(.9f, 1.8f), 0, fade(WHITE, .22f)); }
    if (snowOn && fabsf(wind) > .9f) for (auto& h : houses) if (h.vel < 1 && rf(0, 1) < dt * 7) { int s = wind > 0; float u = rf(.1f, .95f), x, y; roofPt(h, s, u, x, y); if (h.T[s][(int)(u * 24)] > 3) part(P_PUFF, x, y - h.T[s][(int)(u * 24)], wind * rf(60, 130), rf(-34, 6), rf(.8f, 1.9f), rf(.6f, 1.2f), 60, WHITE); }
    if (snowOn) for (auto& f : flakes) {
        float dep = f.kind == 0 ? .6f : f.kind == 1 ? .9f : f.kind == 2 ? 1.6f : 1; f.y += f.v * dt * (1 + .15f * fabsf(wind)); f.x += (wind * 95 * dep + sinf(t * (.6f + f.r * .05f) + f.ph) * 13) * dt; if (f.x < -160) f.x += BW + 320; if (f.x > BW + 160) f.x -= BW + 320;
        if (f.back) for (auto& h : houses) { float u = fabsf(f.x - h.x) / (h.w / 2 + h.ov); if (u < 1) { int s = f.x > h.x; float x, y; roofPt(h, s, u, x, y); int i = (int)(u * 24); y -= h.T[s][i]; if (f.y > y && f.y < y + 9) { if (!h.slid && h.T[s][i] < h.th) h.T[s][i] += .2f; flakeNew(f, false); break; } } }
        if (f.y > (f.back ? BH * .92f : BH + 12) || (!f.back && f.kind != 2 && f.y > BH - surf(f.x))) flakeNew(f, false);
    }
    static float gt = 0; if ((gt += dt) > 3) { if (snowOn) driftGrow(gt); gt = 0; } driftSettle(dt);
    for (size_t i = 0; i < parts.size();) {
        Part& p = parts[i]; p.life -= dt; p.vy += p.g * dt; float dr = p.kind == P_CONF ? 2.2f : p.kind == P_CLOUD ? 2.4f : .9f; p.vx -= (p.vx - (p.kind == P_CHUNK ? 0 : wind * 40)) * std::min(1.f, dr * dt); if (p.kind == P_CONF || p.kind == P_CLOUD) p.vy *= 1 - std::min(1.f, dr * dt * .8f); p.x += p.vx * dt + (p.kind == P_CONF ? sinf(t * 7 + p.rot) * 30 * dt : 0); p.y += p.vy * dt; p.rot += p.vr * dt; if (p.kind == P_CLOUD) p.r += 26 * dt;
        bool dead = p.life <= 0 || p.x < -60 || p.x > BW + 60;
        if (p.kind == P_DRIFT && p.vy > 0 && p.y >= BH - surf(p.x)) { deposit(p.x, p.m, 13); dead = true; }
        if (p.kind == P_CHUNK) { House& h = houses[p.own]; int k = (int)clampf((p.x - pileX(h, 0)) / (pileX(h, 80) - pileX(h, 0)) * 80, 0, 80); if (p.y >= h.y - h.base[k] - h.pile[k]) { pileAdd(h, p.x, p.m); if (rf(0, 1) < .35f) part(P_PUFF, p.x, h.y - h.pile[k], rf(-40, 40), rf(-60, -10), rf(1, 2), rf(.3f, .7f), 220, WHITE, h.y + 4); dead = true; } }
        if (p.y > p.floor) { if (p.kind == P_CONF) { p.y = p.floor; p.vx = p.vy = p.vr = 0; p.g = 0; } else dead = true; }
        if (dead) { parts[i] = parts.back(); parts.pop_back(); } else i++;
    }
    for (size_t i = 0; i < debris.size();) {
        Debris& d = debris[i]; d.vy += 1050 * dt * (d.floor > 0 ? .55f : 1); d.x += d.vx * dt; d.y += d.vy * dt; d.rot += d.vr * dt; float sz = d.kind == D_BALL ? d.k * .85f : d.kind == D_HAT ? 14 * d.k : 5 * d.k, fl = (d.floor > 0 ? d.floor : BH - surf(d.x)) - sz; bool dead = false;
        if (d.y > fl) { if (d.kind == D_BALL) { ballBurst(d.x, fl, d.k); dead = true; } else { d.y = fl; if (d.vy > 60) puffs(d.x, fl + sz, 5, 5, 50, d.floor > 0 ? d.floor + 6 : 1e9f); d.vy = d.vy > 60 ? -d.vy * .36f : 0; d.vx *= .55f; d.vr *= .5f; if (d.vy == 0) { d.vx = 0; d.vr = 0; } d.life = std::min(d.life, 4.f); } }
        d.life -= dt; if (dead || d.life <= 0) { debris[i] = debris.back(); debris.pop_back(); } else i++;
    }
    for (auto& h : houses) houseStep(h, dt); for (auto& q : gifts) giftStep(q, dt); manStep(bgs, dt); for (auto& s : men) manStep(s, dt);
    for (size_t i = 0; i < wigs.size();) if ((wigs[i].t += dt) > 2.5f) wigs.erase(wigs.begin() + i); else i++;
    for (size_t i = 0; i < sqs.size();) if ((sqs[i].t += dt) > 4.6f) sqs.erase(sqs.begin() + i); else i++;
    starV += (-starA * 130 - starV * 3.2f) * dt; starA += starV * dt;
    // мелкая живность: метеор ночью, птицы днём, заяц
    if (meteorA >= 0) { meteorA += dt; if (meteorA > .9f) { meteorA = -1; meteorT = rf(25, 80); } } else if ((meteorT -= dt) <= 0) { if (env.stars > .7f) { meteorA = 0; mx0 = rf(250, BW - 100); my0 = rf(40, 260); } else meteorT = 20; }
    if ((birdT -= dt) <= 0) { birdT = rf(28, 70); if (env.D > .4f && birds.empty()) { float d = rf(0, 1) < .5f ? -1.f : 1.f, y = rf(130, 330); int n = ri(3, 6); for (int i = 0; i < n; i++) birds.push_back({ (d > 0 ? -60.f : BW + 60) - d * (i + 1) / 2 * 34, y + (i % 2 ? 1 : -1) * ((i + 1) / 2) * 17.f + 30, d * 78, rf(0, 6), rf(.85f, 1.1f) }); } }
    for (size_t i = 0; i < birds.size();) { birds[i].x += (birds[i].v + wind * 14) * dt; birds[i].ph += dt * 9; if (birds[i].x < -260 || birds[i].x > BW + 260) birds.erase(birds.begin() + i); else i++; }
    if (hareX < 0) { if ((hareT -= dt) <= 0) { hareDir = rf(0, 1) < .5f ? -1.f : 1.f; hareX = hareDir > 0 ? 1060.f : 1760.f; harePh = 0; hareRun = 0; } } else { hareRun -= dt; harePh += dt * (hareRun > 0 ? 2.6f : 1.5f); float c = fmodf(harePh, 6); if (c < 3 || hareRun > 0) hareX += hareDir * (hareRun > 0 ? 150 : 62) * dt; if (hareX < 1040 || hareX > 1780) { hareX = -1; hareT = rf(50, 140); } }
}

// ---------------------------------------------------------------- кадр
static void drawFlake(const Flake& f) { C c = fade(WHITE, f.a); if (f.kind == 3) { Tf m(place(f.x, f.y, f.ph + (float)T * .4f, f.r, f.r)); shape(0, 0, 1, 1, c, 5, 1.3f / f.r); } else disc(f.x, f.y, f.r, f.r, c, f.kind == 2 ? 1.f : .7f); }
static void drawParts(bool front) {
    for (auto& p : parts) { bool fr = p.kind == P_DRIFT || p.y > 955; if (fr != front) continue; float a = sat(p.life / std::min(p.max, .5f));
        if (p.kind == P_CONF) { Tf m(place(p.x, p.y, p.rot, p.r, p.r * (.35f + .65f * fabsf(cosf(p.rot * 1.7f))))); rect(-1, -.6f, 1, .6f, fade(p.c, a), fade(p.c, a)); } else if (p.kind == P_SPARK) { glow(p.x, p.y, p.r * 2.4f, fade(p.c, a), 1.5f); }
        else if (p.kind == P_CLOUD) disc(p.x, p.y, p.r, p.r, fade(mul(snowC(), { 1, 1, 1, p.c.a }), sat(p.life / p.max)), 1); else disc(p.x, p.y, p.r, p.r, fade(snowC(), a * .95f), .5f); }
}
static void draw() {
    vb.clear(); cmds.clear(); cur = M(); need(-1); C w1{ 1, 1, 1, 1 }; float t = (float)T;
    quad4(vtx(0, 0, 0, 0, w1, 6), vtx(BW, 0, 1, 0, w1, 6), vtx(0, BH, 0, 1, w1, 6), vtx(BW, BH, 1, 1, w1, 6));
    if (sky.sun) { C c = mixc(rgb(255, 158, 84), rgb(255, 246, 206), sat(env.alt * 1.6f)); glow(sky.x, sky.y, 150, fade(c, .8f), 2); for (int i = 0; i < 12; i++) { float a = i * PI / 6 + t * .05f, r = 74 + 10 * sinf(t * 1.3f + i * 2); addLine(sky.x + cosf(a) * 40, sky.y + sinf(a) * 40, sky.x + cosf(a) * r * 1.5f, sky.y + sinf(a) * r * 1.5f, 13, fade(c, .30f)); } disc(sky.x, sky.y, 46, 46, c); }
    else { disc(sky.x, sky.y, 46, 46, rgb(250, 244, 222)); const float q[4][3] = { { -.3f, -.2f, .22f }, { .25f, .3f, .16f }, { .1f, -.45f, .12f }, { -.35f, .35f, .14f } }; for (auto& p : q) disc(sky.x + p[0] * 46, sky.y + p[1] * 46, p[2] * 46, p[2] * 46, rgb(233, 225, 200)); }
    if (meteorA >= 0) { float p = meteorA / .9f, x = mx0 - 420 * p, y = my0 + 190 * p, a = sinf(PI * p); addLine(x, y, x + 150, y - 68, 3.2f, fade(rgb(230, 242, 255), a)); glow(x, y, 12, fade(WHITE, a), 2); }
    for (auto& b : birds) { float f = sinf(b.ph) * 7; C c = rgb(48, 58, 74, .999f); float s = b.s; line(b.x, b.y, b.x - 11 * s, b.y - f * s - 3, 3, 1.4f, c, false); line(b.x, b.y, b.x + 11 * s, b.y - f * s - 3, 3, 1.4f, c, false); disc(b.x, b.y, 3.2f, 2, c); }
    sprite(spr["mount"], grade(1.38f, 1.16f, .98f, .24f, .24f, .34f)); sprite(spr["mid"], grade(1.45f, 1.30f, 1.28f, .03f));
    for (int i = 0; i < (int)houses.size(); i++) { drawSmoke(houses[i]); drawHouse(houses[i], i); drawPiles(houses[i]); }
    if (hareX >= 0) { float c = fmodf(harePh, 6), hop = (c < 3 || hareRun > 0) ? fabsf(sinf(harePh * PI)) * 13 : 0, d = hareDir, gy = hillAt(1, hareX) + 60; C f = lit(rgb(222, 230, 236)), g = lit(rgb(186, 200, 212)); disc(hareX, gy, 14, 3, fade(rgb(60, 86, 108), .35f), 1); Tf m(place(hareX, gy - hop, hop > 0 ? -d * .12f : 0, d, 1)); disc(-9, -9, 3.6f, 3.6f, f); disc(-2, -7.5f, 10.5f, 7.6f, f); disc(8, -14, 5.6f, 5.2f, f); float e = c >= 3 ? sinf(t * 3) * 1.5f : -4; line(6, -17, 3 + e, -30, 3.6f, 2.8f, f); line(9, -18, 8 + e, -31, 3.6f, 2.8f, g); disc(10, -15, 1, 1.2f, rgb(30, 32, 38)); disc(13.4f, -13, 1.1f, .9f, rgb(224, 140, 140)); }
    for (auto& f : flakes) if (snowOn && f.back) drawFlake(f);
    sprite(spr["front"], grade(1.20f, 1.14f, 1.13f, .02f)); float N = env.night; glowE(tx, ty + 10, th * .62f, 78, fade(rgb(120, 74, 30), N), 1.5f);
    drawMan(bgs); drawTree(); for (auto& s : sqs) drawSquirrel(s);
    for (int i = 0; i < (int)gifts.size(); i++) disc(gifts[i].x, gifts[i].y, gifts[i].w * .62f, 7, fade(rgb(52, 78, 98), .45f), 1);
    for (int i = 0; i < (int)gifts.size(); i++) drawGift(gifts[i], i);
    for (auto& d : debris) if (d.floor > 0) drawDebris(d); drawParts(false);
    for (int i = 0; i < (int)pines.size(); i++) { auto& p = pines[i]; Tf m(skewAt(p[1], -(wind * .016f + wind * .007f * sinf(t * 2.6f + i * 1.9f)))); sprite(spr["pine" + std::to_string(i)], grade(1.75f, 1.45f, 1.42f, .015f)); }
    for (auto& f : flakes) if (snowOn && !f.back) drawFlake(f);
    for (auto& s : men) drawMan(s); for (auto& b : balls) { disc(b.x, BH - surf(b.x) + 1, b.r * .95f, 5, fade(rgb(90, 118, 142), .35f), 1); snowball(b.x, ballY(b), b.r, b.rot, snowC()); } for (auto& d : debris) if (d.floor <= 0) drawDebris(d);
    C a = snowC(), b = snowC(.42f), c = snowC(.85f); need(-1);
    for (int i = 0; i < DN - 1; i++) { float x0 = i * DS, x1 = x0 + DS, y0 = BH - ds[i], y1 = BH - ds[i + 1], q0 = std::min(BH, y0 + 13), q1 = std::min(BH, y1 + 13); C e0 = mixc(a, b, (q0 - y0) / 13), e1 = mixc(a, b, (q1 - y1) / 13); quad4(sv(x0, y0, a), sv(x1, y1, a), sv(x0, q0, e0), sv(x1, q1, e1)); quad4(sv(x0, q0, e0), sv(x1, q1, e1), sv(x0, BH, mixc(e0, c, sat(ds[i] / 60))), sv(x1, BH, mixc(e1, c, sat(ds[i + 1] / 60)))); }
    drawParts(true);
    need(-1); quad4(vtx(0, 0, -1, -1, w1, 7), vtx(BW, 0, 1, -1, w1, 7), vtx(0, BH, -1, 1, w1, 7), vtx(BW, BH, 1, 1, w1, 7));
}
static void flush(ID3D11Texture2D* dst) {
    if (vb.size() > vcap) { if (vbuf) vbuf->Release(); vcap = vb.size() * 3 / 2 + 4096; D3D11_BUFFER_DESC d{ (UINT)(vcap * sizeof(V)), D3D11_USAGE_DYNAMIC, D3D11_BIND_VERTEX_BUFFER, D3D11_CPU_ACCESS_WRITE }; vbuf = nullptr; ck(dev->CreateBuffer(&d, nullptr, &vbuf), "vb"); }
    D3D11_MAPPED_SUBRESOURCE m; ck(ctx->Map(vbuf, 0, D3D11_MAP_WRITE_DISCARD, 0, &m), "map"); memcpy(m.pData, vb.data(), vb.size() * sizeof(V)); ctx->Unmap(vbuf, 0);
    float k[16] = { vk, vox, voy, (float)fmod(T, 7200.0), (float)SW, (float)SH, env.D, env.dusk, sky.x, sky.y, sky.sun ? 1.f : 0.f, env.alt, env.aurora, env.stars, env.moon, wind };
    ck(ctx->Map(cbuf, 0, D3D11_MAP_WRITE_DISCARD, 0, &m), "map"); memcpy(m.pData, k, sizeof k); ctx->Unmap(cbuf, 0);
    UINT st = sizeof(V), of = 0; ctx->IASetVertexBuffers(0, 1, &vbuf, &st, &of); float z[4] = { 0, 0, 0, 1 }; ctx->OMSetRenderTargets(1, &msRtv, nullptr); ctx->ClearRenderTargetView(msRtv, z);
    for (auto& c : cmds) if (c.count) { ID3D11ShaderResourceView* s = texs[c.tex < 0 ? 0 : c.tex]; ctx->PSSetShaderResources(0, 1, &s); ctx->Draw(c.count, c.start); }
    ctx->ResolveSubresource(dst, 0, msTex, 0, DXGI_FORMAT_B8G8R8A8_UNORM);
}

// ================================================================ загрузка и сохранение
static void loadWorld() {
    std::ifstream f(Dir + L"\\assets\\assets.txt"); if (!f) throw Fatal{ "assets.txt", E_FAIL }; string l;
    while (std::getline(f, l)) {
        std::istringstream s(l); string k; s >> k;
        if (k == "S") { string n; Sprite p; s >> n >> p.x >> p.y >> p.w >> p.h; p.tex = loadTex(Dir + L"\\assets\\" + wstring(n.begin(), n.end()) + L".png"); spr[n] = p; }
        else if (k == "H") { House h{}; s >> h.x >> h.y >> h.w >> h.dn; houseInit(h, (int)houses.size()); houses.push_back(h); }
        else if (k == "L") { int i, r, g, b; Light q; s >> i >> q.x >> q.y >> q.r >> r >> g >> b; q.c = rgb(r, g, b); if (i == 9) treeLi.push_back(q); else houses.at(i).li.push_back(q); }
        else if (k == "T") s >> tx >> ty >> th; else if (k == "G") { Gift g{}; s >> g.x >> g.y >> g.w >> g.h; g.jig = g.hop = 9; g.open = -1; g.toy = -1; gifts.push_back(g); }
        else if (k == "P") { std::array<float, 3> p; s >> p[0] >> p[1] >> p[2]; pines.push_back(p); } else if (k == "Y") { string n; s >> n; int i = n[1] - '1'; for (int j = 0; j < 241; j++) s >> hillY[i][j]; }
    }
    float p1 = rf(0, 6), p2 = rf(0, 6), p3 = rf(0, 6);
    for (int i = 0; i < DN; i++) { float a = i * DS / (BW / (2 * PI)), u = .5f + .22f * sinf(2 * a + p1) + .17f * sinf(5 * a + p2) + .11f * sinf(11 * a + p3); dh[i] = 7 + 14 * u; dcap[i] = 34 + 30 * u; dstir[i] = 0; }
    flakes.resize(460); for (auto& q : flakes) flakeNew(q, true); bgs = Snowman{}; bgs.bg = true; bgs.t = 99; bgs.x = 655; bgs.k = .74f; bgs.y = hillAt(2, 655) + 20;
}
static void save() {
    dirty = false; if (headless) return; std::ofstream f(Data + L"\\scene.sav"); f << "moon " << sky.ux[0] << ' ' << sky.uy[0] << "\nsun " << sky.ux[1] << ' ' << sky.uy[1] << "\n";
    for (auto& s : men) if (s.t >= 99) f << "man " << s.x << ' ' << s.k << "\n"; for (auto& b : balls) if (b.r >= 8) f << "ball " << b.x << ' ' << b.r << "\n"; for (size_t i = 0; i < houses.size(); i++) { float a = 0; for (auto& r : houses[i].T) for (float v : r) a += v / 50; f << "roof " << i << ' ' << a << "\n"; }
}
static void restore() {
    std::ifstream f(Data + L"\\scene.sav"); string k;
    while (f >> k) { float a, b; if (!(f >> a >> b)) break; if (k == "moon") { sky.ux[0] = a; sky.uy[0] = b; } else if (k == "sun") { sky.ux[1] = a; sky.uy[1] = b; } else if (k == "ball" && balls.size() < 7) balls.push_back({ clampf(a, 20, BW - 20), clampf(b, 8, 58), 0, 0 });
        else if (k == "man" && men.size() < 4) { Snowman s{}; s.x = clampf(a, 60, BW - 60); s.k = clampf(b, .4f, 1.1f); s.y = BH - 14; s.bg = false; s.t = 99; s.carrot = 1; s.arm[0] = s.arm[1] = s.shiver = s.blinkT = 9; men.push_back(s); }
        else if (k == "roof" && a >= 0 && a < houses.size()) for (auto& r : houses[(int)a].T) for (int i = 0; i < 25; i++) r[i] = clampf(b, 0, houses[(int)a].th) * (.9f + .2f * vnoise(i * .35f)); }
}
// стол закрыли и вернулись: сугробы от крыш убраны, крыши снова копят снег; подарки - если не было пару минут
static void comeBack(float away) {
    for (auto& h : houses) { if (h.slid) { h.slid = false; for (float& p : h.pile) p = 0; } h.clicks = 0; if (snowOn && !h.fresh) for (auto& r : h.T) for (float& v : r) v = std::min(h.th * .85f, v + .045f * std::min(away, 900.f)); h.fresh = false; }
    if (away >= 120) for (auto& g : gifts) { g.done = false; g.open = -1; g.toy = -1; g.clicks = 0; } if (snowOn) driftGrow(std::min(away, 900.f));
}

// ================================================================ окна и мышь
static HWND wnd, trap, host, view, list; static bool raised = false; static Hit drag; static float dox, doy; static bool quit = false, again = false; static DWORD trapOff = 0;
static std::atomic<bool> stopAll{ false }, deskOpen{ false }; static std::mutex icoLock; static vector<RECT> icons;

// куда встроиться: Windows 11 24H2+ - в сам Progman под слой значков, раньше - в WorkerW позади значков
static bool findDesk() {
    HWND pm = FindWindowW(L"Progman", nullptr); if (!pm) return false; DWORD_PTR r; SendMessageTimeoutW(pm, 0x052C, 0xD, 1, SMTO_NORMAL, 1000, &r);
    view = FindWindowExW(pm, nullptr, L"SHELLDLL_DefView", nullptr); raised = view && (GetWindowLongW(pm, GWL_EXSTYLE) & WS_EX_NOREDIRECTIONBITMAP); HWND top = view ? pm : nullptr; host = raised ? pm : nullptr;
    for (HWND k = nullptr; !view && (k = FindWindowExW(nullptr, k, L"WorkerW", nullptr));) if ((view = FindWindowExW(k, nullptr, L"SHELLDLL_DefView", nullptr))) top = k;
    if (!view) return false; if (!host && top != pm) host = FindWindowExW(nullptr, top, L"WorkerW", nullptr); if (!host) host = FindWindowExW(pm, nullptr, L"WorkerW", nullptr);
    if (!host) { host = pm; raised = top == pm; } list = FindWindowExW(view, nullptr, L"SysListView32", nullptr); return true;
}
// прямоугольники значков: спрашиваем у проводника редко и в отдельном потоке
// ---------------------------------------------------------------- значок у часов: живёт, пока идёт зима. Свой поток, чтобы открытое меню не останавливало снег
static const UINT WM_TRAY = WM_APP + 1; static UINT taskbarMsg;
static bool russian() { return PRIMARYLANGID(GetUserDefaultUILanguage()) == LANG_RUSSIAN; }      // как в программе: Windows на русском - русский, иначе английский
static LRESULT CALLBACK trayProc(HWND h, UINT m, WPARAM w, LPARAM l) {
    static bool added = false, ru = russian(); NOTIFYICONDATAW d{ sizeof d }; d.hWnd = h; d.uID = 1;
    if (m == WM_TIMER || (m == taskbarMsg && m)) {
        if (m != WM_TIMER) added = false;
        if (stopAll) { KillTimer(h, 1); EndMenu(); DestroyWindow(h); return 0; }
        if (!added) {      // при входе в Windows панель задач появляется не сразу - пробуем, пока не выйдет
            static HICON ic = nullptr; if (!ic) ic = (HICON)LoadImageW(GetModuleHandleW(nullptr), MAKEINTRESOURCEW(1), IMAGE_ICON, GetSystemMetrics(SM_CXSMICON), GetSystemMetrics(SM_CYSMICON), 0);
            d.uFlags = NIF_MESSAGE | NIF_ICON | NIF_TIP | NIF_SHOWTIP; d.uCallbackMessage = WM_TRAY; d.hIcon = ic; wcscpy_s(d.szTip, ru ? L"Winterland: зима включена" : L"Winterland: winter is on");
            if (Shell_NotifyIconW(NIM_ADD, &d)) { added = true; d.uVersion = NOTIFYICON_VERSION_4; Shell_NotifyIconW(NIM_SETVERSION, &d); }
        }
        return 0;
    }
    if (m == WM_TRAY) {
        if (LOWORD(l) == NIN_SELECT || LOWORD(l) == NIN_KEYSELECT) PostMessageW(h, WM_COMMAND, 1, 0);
        else if (LOWORD(l) == WM_CONTEXTMENU) {
            HMENU k = CreatePopupMenu(); AppendMenuW(k, MF_STRING, 1, ru ? L"Открыть Winterland" : L"Open Winterland"); AppendMenuW(k, MF_SEPARATOR, 0, nullptr); AppendMenuW(k, MF_STRING, 2, ru ? L"Отключить и вернуть как было" : L"Turn off and restore"); SetMenuDefaultItem(k, 1, FALSE);
            SetForegroundWindow(h); TrackPopupMenu(k, TPM_RIGHTBUTTON, GET_X_LPARAM(w), GET_Y_LPARAM(w), 0, h, nullptr); PostMessageW(h, WM_NULL, 0, 0); DestroyMenu(k);
        }
        return 0;
    }
    if (m == WM_COMMAND) {
        if (LOWORD(w) == 1) ShellExecuteW(nullptr, L"open", (Dir + L"\\Winterland.exe").c_str(), nullptr, Dir.c_str(), SW_SHOWNORMAL);
        if (LOWORD(w) == 2 && packaged()) ShellExecuteW(nullptr, L"open", (Dir + L"\\Winterland.exe").c_str(), L"--off", Dir.c_str(), SW_SHOWNORMAL);      // в пакете автозапуском ведает Windows, его отключает программа
        else if (LOWORD(w) == 2) { RegDeleteKeyValueW(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\CurrentVersion\\Run", L"Winterland"); if (HANDLE e = OpenEventW(EVENT_MODIFY_STATE, FALSE, L"Local\\Winterland.Stop")) { SetEvent(e); CloseHandle(e); } }      // то же, что кнопка в программе
        return 0;
    }
    if (m == WM_DESTROY) { Shell_NotifyIconW(NIM_DELETE, &d); PostQuitMessage(0); return 0; }
    return DefWindowProcW(h, m, w, l);
}
static void trayThread() {
    CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED); taskbarMsg = RegisterWindowMessageW(L"TaskbarCreated"); WNDCLASSW wc{}; wc.lpfnWndProc = trayProc; wc.hInstance = GetModuleHandleW(nullptr); wc.lpszClassName = L"WinterlandTray"; RegisterClassW(&wc);
    HWND h = CreateWindowExW(WS_EX_TOOLWINDOW, wc.lpszClassName, L"Winterland", WS_POPUP, 0, 0, 0, 0, nullptr, nullptr, wc.hInstance, nullptr); if (h) { SetTimer(h, 1, 250, nullptr); PostMessageW(h, WM_TIMER, 1, 0); MSG g; while (GetMessageW(&g, nullptr, 0, 0) > 0) { TranslateMessage(&g); DispatchMessageW(&g); } }
    CoUninitialize();
}
static void iconThread() {
    CoInitializeEx(nullptr, COINIT_MULTITHREADED); POINT last{ -1, -1 }; ULONGLONG at = 0;
    while (!stopAll) {
        Sleep(200); POINT p; if (!deskOpen || !GetCursorPos(&p) || (p.x == last.x && p.y == last.y && at) || GetTickCount64() - at < 2000) continue; last = p; at = GetTickCount64();
        vector<RECT> v; IAccessible* a = nullptr;
        if (list && IsWindowVisible(list) && SUCCEEDED(AccessibleObjectFromWindow(list, (DWORD)OBJID_CLIENT, IID_PPV_ARGS(&a))) && a) { long n = 0; a->get_accChildCount(&n); for (long i = 1; i <= std::min(n, 600L) && !stopAll; i++) { VARIANT c; c.vt = VT_I4; c.lVal = i; long x, y, w, h; if (a->accLocation(&x, &y, &w, &h, c) == S_OK && w > 0) v.push_back({ x, y, x + w, y + h }); } a->Release(); }
        std::lock_guard<std::mutex> g(icoLock); icons.swap(v);
    }
    CoUninitialize();
}
static bool onIcon(POINT p) { std::lock_guard<std::mutex> g(icoLock); for (auto& r : icons) if (PtInRect(&r, p)) return true; return false; }
static void keepOrder() { if (raised && GetWindow(view, GW_HWNDNEXT) != wnd) SetWindowPos(wnd, view, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE); }
static bool cursorAt(float& x, float& y, POINT& p) { if (!GetCursorPos(&p)) return false; x = (p.x - SX - vox) / vk; y = (p.y - SY - voy) / vk; return true; }
static bool isDesk(POINT p) { HWND h = WindowFromPoint(p); if (!h) return false; if (h == trap) return true; h = GetAncestor(h, GA_ROOT); wchar_t c[32] = L""; GetClassNameW(h, c, 32); return !wcscmp(c, L"Progman") || !wcscmp(c, L"WorkerW"); }
static bool deskSeen() { int n = 0; for (int j = 0; j < 7; j++) for (int i = 0; i < 12; i++) n += isDesk({ SX + (LONG)(SW * (i + .5f) / 12), SY + (LONG)(SH * (j + .5f) / 7) }); return n >= 3; }
static LRESULT CALLBACK proc(HWND h, UINT m, WPARAM w, LPARAM l) {
    if (h == trap && trap) switch (m) {
    case WM_MOUSEACTIVATE: return MA_NOACTIVATE;
    case WM_LBUTTONDOWN: case WM_LBUTTONDBLCLK: {
        POINT p{ GET_X_LPARAM(l), GET_Y_LPARAM(l) }; ClientToScreen(h, &p); float x = (p.x - SX - vox) / vk, y = (p.y - SY - voy) / vk; Hit q = hitTest(x, y);
        if (q.t == H_BODY && m == WM_LBUTTONDBLCLK) { sky.ux[sky.sun] = -1; sky.drag = false; drag = {}; dirty = true; return 0; }        // двойной клик - снова сама
        if (q.t == H_BODY) { drag = q; dox = sky.x - x; doy = sky.y - y; SetCapture(h); } else if (q.t == H_BALL) { held = q.i; idle = 0; rollT = 0; } else if (q.t) click(q, x, y); return 0; }
    case WM_LBUTTONUP: case WM_CAPTURECHANGED: if (drag.t == H_BODY && sky.drag) { sky.ux[sky.sun] = sky.x; sky.uy[sky.sun] = sky.y; dirty = true; } sky.drag = false; drag = {}; if (m == WM_LBUTTONUP) ReleaseCapture(); return 0;
    case WM_RBUTTONUP: { ShowWindow(h, SW_HIDE); trapOff = GetTickCount() + 700; POINT p; GetCursorPos(&p); PostMessageW(view, WM_CONTEXTMENU, (WPARAM)view, MAKELPARAM(p.x, p.y)); return 0; }
    }
    if (m == WM_NCHITTEST && h == wnd) return HTTRANSPARENT; if (m == WM_CLOSE || (m == WM_ENDSESSION && w)) { quit = true; return 0; } return DefWindowProcW(h, m, w, l);
}
static void shot(const wchar_t* file) {
    D3D11_TEXTURE2D_DESC d{ (UINT)SW, (UINT)SH, 1, 1, DXGI_FORMAT_B8G8R8A8_UNORM, { 1, 0 }, D3D11_USAGE_DEFAULT, D3D11_BIND_RENDER_TARGET }; ID3D11Texture2D *a, *b; ck(dev->CreateTexture2D(&d, nullptr, &a), "shot"); d.Usage = D3D11_USAGE_STAGING; d.BindFlags = 0; d.CPUAccessFlags = D3D11_CPU_ACCESS_READ; ck(dev->CreateTexture2D(&d, nullptr, &b), "shot");
    draw(); flush(a); ctx->CopyResource(b, a); D3D11_MAPPED_SUBRESOURCE m; ck(ctx->Map(b, 0, D3D11_MAP_READ, 0, &m), "read"); vector<BYTE> px((size_t)SW * SH * 3); for (int y = 0; y < SH; y++) for (int x = 0; x < SW; x++) memcpy(&px[(size_t)(y * SW + x) * 3], (BYTE*)m.pData + y * m.RowPitch + x * 4, 3); ctx->Unmap(b, 0);
    IWICStream* s; IWICBitmapEncoder* e; IWICBitmapFrameEncode* f; IPropertyBag2* o; wic->CreateStream(&s); ck(s->InitializeFromFilename(file, GENERIC_WRITE), "file"); bool jpg = wcsstr(file, L".jpg") != nullptr; ck(wic->CreateEncoder(jpg ? GUID_ContainerFormatJpeg : GUID_ContainerFormatPng, nullptr, &e), "enc"); e->Initialize(s, WICBitmapEncoderNoCache); ck(e->CreateNewFrame(&f, &o), "frame");
    if (jpg) { PROPBAG2 p{}; p.pstrName = const_cast<wchar_t*>(L"ImageQuality"); VARIANT v; VariantInit(&v); v.vt = VT_R4; v.fltVal = .95f; o->Write(1, &p, &v); } f->Initialize(o); f->SetSize(SW, SH); WICPixelFormatGUID g = GUID_WICPixelFormat24bppBGR; f->SetPixelFormat(&g); ck(f->WritePixels(SH, SW * 3, (UINT)px.size(), px.data()), "write"); ck(f->Commit(), "commit"); ck(e->Commit(), "commit");
}
static int run(int argc, wchar_t** argv) {
    if (argc >= 5 && !wcscmp(argv[1], L"--shot")) {
        headless = true; snowOn = false; gHour = (float)_wtof(argv[3]); initDevice(nullptr); loadWorld(); bodyStep(0, true); float n = (float)_wtof(argv[4]); for (int i = 0; i < n * 60; i++) step(1 / 60.f); shot(argv[2]); return 0;
    }
    HANDLE one = CreateMutexW(nullptr, FALSE, L"Local\\Winterland.Scene"); for (int i = 0; GetLastError() == ERROR_ALREADY_EXISTS; i++) { CloseHandle(one); if (argc < 2 || wcscmp(argv[1], L"--again") || i > 40) return 5; Sleep(150); one = CreateMutexW(nullptr, FALSE, L"Local\\Winterland.Scene"); }
    HANDLE stop = CreateEventW(nullptr, FALSE, FALSE, L"Local\\Winterland.Stop"); for (int i = 0; !findDesk(); i++) { if (i > 240) throw Fatal{ "no desktop", E_FAIL }; if (WaitForSingleObject(stop, 500) == WAIT_OBJECT_0) return 0; }      // при входе в Windows стол появляется не сразу
    auto screen = [] { MONITORINFO mi{ sizeof mi }; GetMonitorInfoW(MonitorFromPoint({ 0, 0 }, MONITOR_DEFAULTTOPRIMARY), &mi); return mi.rcMonitor; }; RECT sr = screen(); SX = sr.left; SY = sr.top; SW = sr.right - SX; SH = sr.bottom - SY;
    WNDCLASSW wc{}; wc.lpfnWndProc = proc; wc.hInstance = GetModuleHandleW(nullptr); wc.lpszClassName = L"WinterlandScene"; RegisterClassW(&wc); wc.lpszClassName = L"WinterlandHit"; wc.style = CS_DBLCLKS; wc.hCursor = LoadCursorW(nullptr, IDC_HAND); RegisterClassW(&wc);
    POINT o{ SX, SY }; ScreenToClient(host, &o);
    wnd = CreateWindowExW(WS_EX_LAYERED | WS_EX_TRANSPARENT | WS_EX_NOACTIVATE | WS_EX_NOPARENTNOTIFY, L"WinterlandScene", L"Winterland", WS_CHILD, o.x, o.y, SW, SH, host, nullptr, wc.hInstance, nullptr);
    trap = CreateWindowExW(WS_EX_LAYERED | WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE, L"WinterlandHit", L"", WS_POPUP, 0, 0, 48, 48, nullptr, nullptr, wc.hInstance, nullptr); if (!wnd || !trap) throw Fatal{ "window", HRESULT_FROM_WIN32(GetLastError()) };
    SetLayeredWindowAttributes(wnd, 0, 0, LWA_ALPHA); SetLayeredWindowAttributes(trap, 0, 1, LWA_ALPHA); std::thread ico(iconThread), tray(trayThread); struct Join { std::thread &t, &u; ~Join() { stopAll = true; t.join(); u.join(); } } join{ ico, tray };
    initDevice(wnd); loadWorld(); restore(); bodyStep(0, true); driftSettle(0);
    DEVMODEW dm{}; dm.dmSize = sizeof dm; EnumDisplaySettingsW(nullptr, ENUM_CURRENT_SETTINGS, &dm); int hz = std::max(50, (int)dm.dmDisplayFrequency), sync = std::max(1, (int)(hz / 72.f + .5f)); bool battery = false;
    LARGE_INTEGER fq, a, b; QueryPerformanceFrequency(&fq); QueryPerformanceCounter(&a); ULONGLONG chk = 0, lastSeen = GetTickCount64(), saved = lastSeen; bool seen = false, first = true, shown = false, closing = false; float alpha = 0; BYTE put = 0;
    while (!quit) {
        MSG m; while (PeekMessageW(&m, nullptr, 0, 0, PM_REMOVE)) { TranslateMessage(&m); DispatchMessageW(&m); } ULONGLONG now = GetTickCount64();
        if (now - chk > 400) {
            chk = now; if (WaitForSingleObject(stop, 0) == WAIT_OBJECT_0) { if (!seen) break; closing = true; } RECT nr = screen(); if (!IsWindow(wnd) || !IsWindow(host) || !EqualRect(&nr, &sr)) { again = true; break; }      // проводник перезапустился или сменился экран - начинаем заново
            SYSTEM_POWER_STATUS ps; battery = GetSystemPowerStatus(&ps) && ps.ACLineStatus == 0;
            bool s = deskSeen();
            if (s && !seen) { float away = (now - lastSeen) / 1000.f; if (!first && away > 1.5f) comeBack(away); first = false; QueryPerformanceCounter(&a); curX = -1; } if (s) lastSeen = now; deskOpen = seen = s;
            if (seen) keepOrder(); if (dirty || now - saved > 60000) { saved = now; save(); }
        }
        if (!seen && shown) { ShowWindow(trap, SW_HIDE); if (MsgWaitForMultipleObjects(1, &stop, FALSE, 150, QS_ALLINPUT) == WAIT_OBJECT_0) break; continue; }
        QueryPerformanceCounter(&b); float dt = clampf((float)((b.QuadPart - a.QuadPart) / (double)fq.QuadPart), .001f, .05f); a = b; POINT p{}; float x = -1, y = -1; bool ok = cursorAt(x, y, p), fr = ok && isDesk(p);
        if (drag.t == H_BODY && ok) { float nx = clampf(x + dox, 40, BW - 40), ny = clampf(y + doy, 60, BH * .72f); if (hypotf(nx - sky.x, ny - sky.y) > 2) sky.drag = true; if (sky.drag) { sky.x = nx; sky.y = ny; } }
        if (ok) ballsStep(dt, x, y, fr && !drag.t); step(dt);
        bool vis = IsWindowVisible(trap), hot = drag.t || held >= 0 || (fr && now > trapOff && (vis || !lmbDown()) && hitTest(x, y).t && !onIcon(p));
        if (hot) { HWND under = GetAncestor(WindowFromPoint(p), GA_ROOT), up = nullptr; bool z = under && under != trap && isDesk(p); if (z) up = GetWindow(under, GW_HWNDPREV); if (up == trap) z = false; SetWindowPos(trap, up ? up : HWND_TOP, p.x - 24, p.y - 24, 48, 48, SWP_NOACTIVATE | (z ? 0 : SWP_NOZORDER) | (vis ? 0 : SWP_SHOWWINDOW)); } else if (vis) ShowWindow(trap, SW_HIDE);      // сразу над столом, под всеми окнами
        draw(); ID3D11Texture2D* bb; ck(sc->GetBuffer(0, IID_PPV_ARGS(&bb)), "buffer"); flush(bb); bb->Release(); ck(sc->Present(std::min(4, battery ? sync * 2 : sync), 0), "present");
        if (!shown) { shown = true; ShowWindow(wnd, SW_SHOWNOACTIVATE); keepOrder(); }
        alpha = clampf(alpha + (closing ? -dt / .8f : dt / 1.6f), 0, 1); BYTE lv = (BYTE)(255 * alpha * alpha * (3 - 2 * alpha) + .5f); if (lv != put) SetLayeredWindowAttributes(wnd, 0, put = lv, LWA_ALPHA); if (closing && alpha <= 0) break;      // проявляется и гаснет плавно
    }
    save(); DestroyWindow(trap); if (IsWindow(wnd)) DestroyWindow(wnd); if (!raised && !again) SystemParametersInfoW(SPI_SETDESKWALLPAPER, 0, nullptr, 0); CloseHandle(stop); CloseHandle(one); return 0;      // стол снова как был
}
static void restart() { wchar_t p[MAX_PATH]; GetModuleFileNameW(nullptr, p, MAX_PATH); wstring c = L"\"" + wstring(p) + L"\" --again"; STARTUPINFOW si{ sizeof si }; PROCESS_INFORMATION pi; if (CreateProcessW(p, c.data(), nullptr, nullptr, FALSE, 0, nullptr, nullptr, &si, &pi)) { CloseHandle(pi.hThread); CloseHandle(pi.hProcess); } }
int WINAPI wWinMain(HINSTANCE, HINSTANCE, LPWSTR, int) {
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2); SetPriorityClass(GetCurrentProcess(), BELOW_NORMAL_PRIORITY_CLASS); CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED); wchar_t p[MAX_PATH]; GetModuleFileNameW(nullptr, p, MAX_PATH); Dir = p; Dir.resize(Dir.find_last_of(L'\\')); Data = Dir; if (packaged()) { wchar_t a[MAX_PATH]; if (GetEnvironmentVariableW(L"LOCALAPPDATA", a, MAX_PATH)) { Data = wstring(a) + L"\\Winterland"; CreateDirectoryW(Data.c_str(), nullptr); } }
    int n; wchar_t** v = CommandLineToArgvW(GetCommandLineW(), &n); ULONGLONG born = GetTickCount64();
    try { ck(CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&wic)), "wic"); int r = run(n, v); if (again) { Sleep(1500); restart(); } return r; }
    catch (const Fatal& e) { logf(e.what, e.hr); if ((e.hr == DXGI_ERROR_DEVICE_REMOVED || e.hr == DXGI_ERROR_DEVICE_RESET || e.hr == DXGI_ERROR_DEVICE_HUNG || (wnd && !IsWindow(wnd))) && GetTickCount64() - born > 15000) { Sleep(3000); restart(); } return 2; } catch (const std::exception& e) { logf(e.what()); return 3; }
}
