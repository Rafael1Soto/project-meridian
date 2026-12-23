#pragma once

#include "../core/math_types.hpp"
#include "gl_loader.hpp"
#include "shaders.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <string>
#include <vector>

namespace meridian {

struct UiVertex {
    float x, y;
    float r, g, b, a;
};

// Crisp self-contained batched 2D vector, shape, and aerospace monospace text renderer.
// Renders both screen-space HUD/Map overlays AND off-screen FBO textures for the 5 Cockpit MFDs!
class Canvas2D {
public:
    GLuint prog = 0;
    GLuint vao = 0;
    GLuint vbo = 0;
    std::vector<UiVertex> verts;
    float width = 1280.0f;
    float height = 720.0f;

    void init() {
        prog = gl::compileProgram("UI2D", shaders::UI2D_VS, shaders::UI2D_FS);
        gl::fn.GenVertexArrays(1, &vao);
        gl::fn.GenBuffers(1, &vbo);
        gl::fn.BindVertexArray(vao);
        gl::fn.BindBuffer(GL_ARRAY_BUFFER, vbo);
        gl::fn.EnableVertexAttribArray(0);
        gl::fn.VertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, sizeof(UiVertex), (void*)0);
        gl::fn.EnableVertexAttribArray(1);
        gl::fn.VertexAttribPointer(1, 4, GL_FLOAT, GL_FALSE, sizeof(UiVertex), (void*)(2 * sizeof(float)));
        gl::fn.BindVertexArray(0);
        verts.reserve(32768);
    }

    void begin(float w, float h) {
        width = w;
        height = h;
        verts.clear();
    }

    void flush() {
        if (verts.empty()) return;
        glDisable(GL_DEPTH_TEST);
        glDisable(GL_CULL_FACE);
        glEnable(GL_BLEND);
        glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

        gl::fn.UseProgram(prog);
        gl::fn.Uniform2f(gl::fn.GetUniformLocation(prog, "uScreenSize"), width, height);

        gl::fn.BindVertexArray(vao);
        gl::fn.BindBuffer(GL_ARRAY_BUFFER, vbo);
        gl::fn.BufferData(GL_ARRAY_BUFFER, verts.size() * sizeof(UiVertex), verts.data(), GL_STREAM_DRAW);
        glDrawArrays(GL_TRIANGLES, 0, static_cast<GLsizei>(verts.size()));
        gl::fn.BindVertexArray(0);
        verts.clear();
    }

    void addTri(Vec2 a, Vec2 b, Vec2 c, Vec4 col) {
        verts.push_back({a.x, a.y, col.x, col.y, col.z, col.w});
        verts.push_back({b.x, b.y, col.x, col.y, col.z, col.w});
        verts.push_back({c.x, c.y, col.x, col.y, col.z, col.w});
    }

    void fillRect(float x, float y, float w, float h, Vec4 col) {
        addTri({x, y}, {x + w, y}, {x + w, y + h}, col);
        addTri({x, y}, {x + w, y + h}, {x, y + h}, col);
    }

    void strokeRect(float x, float y, float w, float h, float t, Vec4 col) {
        fillRect(x, y, w, t, col);
        fillRect(x, y + h - t, w, t, col);
        fillRect(x, y + t, t, h - 2.0f * t, col);
        fillRect(x + w - t, y + t, t, h - 2.0f * t, col);
    }

    void line(Vec2 a, Vec2 b, float thickness, Vec4 col) {
        Vec2 d = b - a;
        float len = std::sqrt(d.x * d.x + d.y * d.y);
        if (len < 1e-4f) return;
        Vec2 n{-d.y / len * (thickness * 0.5f), d.x / len * (thickness * 0.5f)};
        addTri(a - n, b - n, b + n, col);
        addTri(a - n, b + n, a + n, col);
    }

    void dashedLine(Vec2 a, Vec2 b, float thickness, float dashLen, float gapLen, Vec4 col) {
        Vec2 d = b - a;
        float len = std::sqrt(d.x * d.x + d.y * d.y);
        if (len < 1e-3f) return;
        Vec2 dir = d * (1.0f / len);
        float pos = 0.0f;
        while (pos < len) {
            float end = std::min(len, pos + dashLen);
            line(a + dir * pos, a + dir * end, thickness, col);
            pos += dashLen + gapLen;
        }
    }

    void fillCircle(Vec2 c, float r, int segs, Vec4 col) {
        for (int i = 0; i < segs; ++i) {
            float a0 = (static_cast<float>(i) / segs) * TAUf;
            float a1 = (static_cast<float>(i + 1) / segs) * TAUf;
            addTri(c, {c.x + std::cos(a0) * r, c.y + std::sin(a0) * r},
                      {c.x + std::cos(a1) * r, c.y + std::sin(a1) * r}, col);
        }
    }

    void strokeArc(Vec2 c, float r, float startAng, float endAng, int segs, float thickness, Vec4 col) {
        for (int i = 0; i < segs; ++i) {
            float t0 = static_cast<float>(i) / segs;
            float t1 = static_cast<float>(i + 1) / segs;
            float a0 = lerp(startAng, endAng, t0);
            float a1 = lerp(startAng, endAng, t1);
            line({c.x + std::cos(a0) * r, c.y + std::sin(a0) * r},
                 {c.x + std::cos(a1) * r, c.y + std::sin(a1) * r}, thickness, col);
        }
    }

    void strokeCircle(Vec2 c, float r, int segs, float thickness, Vec4 col) {
        strokeArc(c, r, 0.0f, TAUf, segs, thickness, col);
    }

    void strokeEllipse(Vec2 c, float rx, float ry, int segs, float thickness, Vec4 col) {
        for (int i = 0; i < segs; ++i) {
            float a0 = (static_cast<float>(i) / segs) * TAUf;
            float a1 = (static_cast<float>(i + 1) / segs) * TAUf;
            line({c.x + std::cos(a0) * rx, c.y + std::sin(a0) * ry},
                 {c.x + std::cos(a1) * rx, c.y + std::sin(a1) * ry}, thickness, col);
        }
    }

    void strokeHex(Vec2 c, float r, float thickness, Vec4 col, float rotOffset = 0.0f) {
        for (int i = 0; i < 6; ++i) {
            float a0 = rotOffset + (static_cast<float>(i) / 6.0f) * TAUf;
            float a1 = rotOffset + (static_cast<float>(i + 1) / 6.0f) * TAUf;
            line({c.x + std::cos(a0) * r, c.y + std::sin(a0) * r},
                 {c.x + std::cos(a1) * r, c.y + std::sin(a1) * r}, thickness, col);
        }
    }

    void fillHex(Vec2 c, float r, Vec4 col, float rotOffset = 0.0f) {
        for (int i = 0; i < 6; ++i) {
            float a0 = rotOffset + (static_cast<float>(i) / 6.0f) * TAUf;
            float a1 = rotOffset + (static_cast<float>(i + 1) / 6.0f) * TAUf;
            addTri(c, {c.x + std::cos(a0) * r, c.y + std::sin(a0) * r},
                      {c.x + std::cos(a1) * r, c.y + std::sin(a1) * r}, col);
        }
    }

    void progressBar(float x, float y, float w, float h, float pct, Vec4 fillCol, Vec4 bgCol, Vec4 borderCol) {
        fillRect(x, y, w, h, bgCol);
        float p = clamp(pct, 0.0f, 1.0f);
        if (p > 0.001f) fillRect(x + 1.5f, y + 1.5f, (w - 3.0f) * p, h - 3.0f, fillCol);
        strokeRect(x, y, w, h, 1.2f, borderCol);
    }

    // Compact 5x7 crisp aerospace monospace bitmap font
    static const uint8_t* glyph5x7(char ch) {
        if (ch >= 'a' && ch <= 'z') ch = static_cast<char>(ch - 'a' + 'A');
        // Each glyph is 7 rows of 5 bits (MSB=bit 4 left, LSB=bit 0 right)
        static const uint8_t SPACE[7] = {0,0,0,0,0,0,0};
        switch (ch) {
            case 'A': { static const uint8_t g[7]={0x0E,0x11,0x11,0x1F,0x11,0x11,0x11}; return g; }
            case 'B': { static const uint8_t g[7]={0x1E,0x11,0x11,0x1E,0x11,0x11,0x1E}; return g; }
            case 'C': { static const uint8_t g[7]={0x0E,0x11,0x10,0x10,0x10,0x11,0x0E}; return g; }
            case 'D': { static const uint8_t g[7]={0x1C,0x12,0x11,0x11,0x11,0x12,0x1C}; return g; }
            case 'E': { static const uint8_t g[7]={0x1F,0x10,0x10,0x1E,0x10,0x10,0x1F}; return g; }
            case 'F': { static const uint8_t g[7]={0x1F,0x10,0x10,0x1E,0x10,0x10,0x10}; return g; }
            case 'G': { static const uint8_t g[7]={0x0E,0x11,0x10,0x17,0x11,0x11,0x0F}; return g; }
            case 'H': { static const uint8_t g[7]={0x11,0x11,0x11,0x1F,0x11,0x11,0x11}; return g; }
            case 'I': { static const uint8_t g[7]={0x0E,0x04,0x04,0x04,0x04,0x04,0x0E}; return g; }
            case 'J': { static const uint8_t g[7]={0x07,0x02,0x02,0x02,0x12,0x12,0x0C}; return g; }
            case 'K': { static const uint8_t g[7]={0x11,0x12,0x14,0x18,0x14,0x12,0x11}; return g; }
            case 'L': { static const uint8_t g[7]={0x10,0x10,0x10,0x10,0x10,0x10,0x1F}; return g; }
            case 'M': { static const uint8_t g[7]={0x11,0x1B,0x15,0x15,0x11,0x11,0x11}; return g; }
            case 'N': { static const uint8_t g[7]={0x11,0x19,0x15,0x13,0x11,0x11,0x11}; return g; }
            case 'O': { static const uint8_t g[7]={0x0E,0x11,0x11,0x11,0x11,0x11,0x0E}; return g; }
            case 'P': { static const uint8_t g[7]={0x1E,0x11,0x11,0x1E,0x10,0x10,0x10}; return g; }
            case 'Q': { static const uint8_t g[7]={0x0E,0x11,0x11,0x11,0x15,0x12,0x0D}; return g; }
            case 'R': { static const uint8_t g[7]={0x1E,0x11,0x11,0x1E,0x14,0x12,0x11}; return g; }
            case 'S': { static const uint8_t g[7]={0x0F,0x10,0x10,0x0E,0x01,0x01,0x1E}; return g; }
            case 'T': { static const uint8_t g[7]={0x1F,0x04,0x04,0x04,0x04,0x04,0x04}; return g; }
            case 'U': { static const uint8_t g[7]={0x11,0x11,0x11,0x11,0x11,0x11,0x0E}; return g; }
            case 'V': { static const uint8_t g[7]={0x11,0x11,0x11,0x11,0x11,0x0A,0x04}; return g; }
            case 'W': { static const uint8_t g[7]={0x11,0x11,0x11,0x15,0x15,0x1B,0x11}; return g; }
            case 'X': { static const uint8_t g[7]={0x11,0x11,0x0A,0x04,0x0A,0x11,0x11}; return g; }
            case 'Y': { static const uint8_t g[7]={0x11,0x11,0x0A,0x04,0x04,0x04,0x04}; return g; }
            case 'Z': { static const uint8_t g[7]={0x1F,0x01,0x02,0x04,0x08,0x10,0x1F}; return g; }
            case '0': { static const uint8_t g[7]={0x0E,0x11,0x13,0x15,0x19,0x11,0x0E}; return g; }
            case '1': { static const uint8_t g[7]={0x04,0x0C,0x04,0x04,0x04,0x04,0x0E}; return g; }
            case '2': { static const uint8_t g[7]={0x0E,0x11,0x01,0x06,0x08,0x10,0x1F}; return g; }
            case '3': { static const uint8_t g[7]={0x1E,0x01,0x01,0x0E,0x01,0x01,0x1E}; return g; }
            case '4': { static const uint8_t g[7]={0x02,0x06,0x0A,0x12,0x1F,0x02,0x02}; return g; }
            case '5': { static const uint8_t g[7]={0x1F,0x10,0x1E,0x01,0x01,0x11,0x0E}; return g; }
            case '6': { static const uint8_t g[7]={0x0E,0x10,0x10,0x1E,0x11,0x11,0x0E}; return g; }
            case '7': { static const uint8_t g[7]={0x1F,0x01,0x02,0x04,0x08,0x08,0x08}; return g; }
            case '8': { static const uint8_t g[7]={0x0E,0x11,0x11,0x0E,0x11,0x11,0x0E}; return g; }
            case '9': { static const uint8_t g[7]={0x0E,0x11,0x11,0x0F,0x01,0x01,0x0E}; return g; }
            case ':': { static const uint8_t g[7]={0x00,0x04,0x04,0x00,0x04,0x04,0x00}; return g; }
            case '.': { static const uint8_t g[7]={0x00,0x00,0x00,0x00,0x00,0x0C,0x0C}; return g; }
            case ',': { static const uint8_t g[7]={0x00,0x00,0x00,0x00,0x04,0x04,0x08}; return g; }
            case '-': { static const uint8_t g[7]={0x00,0x00,0x00,0x1F,0x00,0x00,0x00}; return g; }
            case '+': { static const uint8_t g[7]={0x00,0x04,0x04,0x1F,0x04,0x04,0x00}; return g; }
            case '/': { static const uint8_t g[7]={0x01,0x02,0x02,0x04,0x08,0x08,0x10}; return g; }
            case '%': { static const uint8_t g[7]={0x19,0x1A,0x02,0x04,0x08,0x0B,0x13}; return g; }
            case '[': { static const uint8_t g[7]={0x0E,0x08,0x08,0x08,0x08,0x08,0x0E}; return g; }
            case ']': { static const uint8_t g[7]={0x0E,0x02,0x02,0x02,0x02,0x02,0x0E}; return g; }
            case '(': { static const uint8_t g[7]={0x02,0x04,0x08,0x08,0x08,0x04,0x02}; return g; }
            case ')': { static const uint8_t g[7]={0x08,0x04,0x02,0x02,0x02,0x04,0x08}; return g; }
            case '<': { static const uint8_t g[7]={0x02,0x04,0x08,0x10,0x08,0x04,0x02}; return g; }
            case '>': { static const uint8_t g[7]={0x08,0x04,0x02,0x01,0x02,0x04,0x08}; return g; }
            case '!': { static const uint8_t g[7]={0x04,0x04,0x04,0x04,0x04,0x00,0x04}; return g; }
            case '|': { static const uint8_t g[7]={0x04,0x04,0x04,0x04,0x04,0x04,0x04}; return g; }
            case '_': { static const uint8_t g[7]={0x00,0x00,0x00,0x00,0x00,0x00,0x1F}; return g; }
            case '=': { static const uint8_t g[7]={0x00,0x00,0x1F,0x00,0x1F,0x00,0x00}; return g; }
            case '#': { static const uint8_t g[7]={0x0A,0x1F,0x0A,0x0A,0x1F,0x0A,0x00}; return g; }
            case '&': { static const uint8_t g[7]={0x0C,0x12,0x14,0x08,0x15,0x12,0x0D}; return g; }
            case '\'': { static const uint8_t g[7]={0x04,0x04,0x08,0x00,0x00,0x00,0x00}; return g; }
            default: return SPACE;
        }
    }

    float textWidth(const std::string& s, float scale) const {
        return static_cast<float>(s.size()) * 6.0f * scale;
    }

    void text(float x, float y, const std::string& s, float scale, Vec4 col) {
        float cx = x;
        for (char ch : s) {
            const uint8_t* g = glyph5x7(ch);
            for (int r = 0; r < 7; ++r) {
                uint8_t row = g[r];
                if (!row) continue;
                for (int c = 0; c < 5; ++c) {
                    if (row & (1u << (4 - c))) {
                        fillRect(cx + c * scale, y + r * scale, scale, scale, col);
                    }
                }
            }
            cx += 6.0f * scale;
        }
    }

    void textCentered(float cx, float y, const std::string& s, float scale, Vec4 col) {
        text(cx - textWidth(s, scale) * 0.5f, y, s, scale, col);
    }

    void textShadow(float x, float y, const std::string& s, float scale, Vec4 col, Vec4 shadowCol = {0.0f, 0.0f, 0.0f, 0.72f}) {
        float off = std::max(1.0f, scale * 0.75f);
        text(x + off, y + off, s, scale, shadowCol);
        text(x, y, s, scale, col);
    }

    void textCenteredShadow(float cx, float y, const std::string& s, float scale, Vec4 col, Vec4 shadowCol = {0.0f, 0.0f, 0.0f, 0.72f}) {
        textShadow(cx - textWidth(s, scale) * 0.5f, y, s, scale, col, shadowCol);
    }
};

} // namespace meridian
