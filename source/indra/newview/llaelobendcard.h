/** Bends worn hair and jewelry on the graphics card. SPDX-License-Identifier: LGPL-2.1-only */
#pragma once

// Include after the OpenGL functions are declared. No other viewer headers.
#include "llaelobend.h"

#include <algorithm>
#include <cmath>
#include <mutex>
#include <utility>
#include <vector>

// The points of a mesh are sent once. Each frame only the table of steps is
// new: the card reads both and writes the bent places and normals straight
// into the vertex buffers the viewer draws from. Shadows, mirrors and every
// material then draw them like any other mesh.
namespace AeloBend
{
class Card
{
public:
    // The points of one face on the card. Let go of, it is deleted at the
    // next chance on the thread that draws.
    class Mesh
    {
    public:
        Mesh() = default;
        Mesh(Mesh&& other) noexcept { swap(other); }
        Mesh& operator=(Mesh&& other) noexcept { swap(other); return *this; }
        Mesh(const Mesh&) = delete;
        Mesh& operator=(const Mesh&) = delete;
        ~Mesh()
        {
            if (!mBuffer && !mLayout) return;
            const std::lock_guard<std::mutex> lock(gate());
            gone().push_back({mBuffer, mLayout});
        }
        explicit operator bool() const { return mBuffer != 0; }

    private:
        friend class Card;
        GLuint mBuffer = 0, mLayout = 0;
        void swap(Mesh& other) noexcept { std::swap(mBuffer, other.mBuffer); std::swap(mLayout, other.mLayout); }
    };
    struct Job
    {
        const Mesh* mesh = nullptr;
        Span span;                       // of the points that move
        std::uint32_t row = 0;           // where its steps start in the table
        GLuint buffer = 0;               // what the viewer draws from
        std::size_t places = 0, normals = 0; // bytes in there, of the first point of the face
        bool lit = false;                // it has normals
    };

    // Asks once. The driver has to bend a few points exactly like the
    // processor does, or everything stays on the processor.
    bool ready(float version, GLuint unit)
    {
        if (!mAsked)
        {
            mAsked = true;
            if (version < 4.f) return false;
            // Places and normals lie in one buffer. Where a driver does not
            // write both in one run, it gets two.
            begin();
            if (!program(mPlaces, true, false) || !program(mNormals, false, true)) return false;
            mOneRun = program(mBoth, true, true);
            mReady = mOneRun && tried(unit);
            if (!mReady)
            {
                mOneRun = false;
                mReady = tried(unit);
            }
        }
        return mReady;
    }
    std::size_t mostRows() const { return mMostRows; }

    // Deletes what was let go of.
    static void tidy()
    {
        const std::lock_guard<std::mutex> lock(gate());
        for (const auto& each : gone())
        {
            if (each.layout) glDeleteVertexArrays(1, &each.layout);
            if (each.buffer) glDeleteBuffers(1, &each.buffer);
        }
        gone().clear();
    }

    Mesh load(const std::vector<Point>& points)
    {
        tidy();
        Mesh mesh;
        if (points.empty()) return mesh;
        glGenBuffers(1, &mesh.mBuffer);
        glGenVertexArrays(1, &mesh.mLayout);
        glBindVertexArray(mesh.mLayout);
        glBindBuffer(GL_ARRAY_BUFFER, mesh.mBuffer);
        glBufferData(GL_ARRAY_BUFFER, GLsizeiptr(points.size() * sizeof(Point)), points.data(), GL_STATIC_DRAW);
        constexpr GLsizei size = sizeof(Point);
        const auto at = [](std::size_t offset) { return reinterpret_cast<const void*>(offset); };
        for (GLuint i = 0; i < 5; ++i) glEnableVertexAttribArray(i);
        glVertexAttribPointer(0, 4, GL_FLOAT, GL_FALSE, size, at(offsetof(Point, place)));
        glVertexAttribPointer(1, 3, GL_SHORT, GL_TRUE, size, at(offsetof(Point, normal)));
        glVertexAttribIPointer(2, 1, GL_UNSIGNED_BYTE, size, at(offsetof(Point, kind)));
        glVertexAttribIPointer(3, 4, GL_UNSIGNED_SHORT, size, at(offsetof(Point, step)));
        glVertexAttribPointer(4, 4, GL_UNSIGNED_SHORT, GL_TRUE, size, at(offsetof(Point, share)));
        glBindVertexArray(mViewer);
        glBindBuffer(GL_ARRAY_BUFFER, 0);
        return mesh;
    }

    // No shader and no vertex buffer of the viewer may be in use. unit: the
    // texture unit that is active now.
    void run(const std::vector<Row>& rows, const std::vector<Job>& jobs, GLuint unit)
    {
        tidy();
        if (rows.empty() || jobs.empty()) return;
        glBindBuffer(GL_TEXTURE_BUFFER, mRows);
        glBufferData(GL_TEXTURE_BUFFER, GLsizeiptr(rows.size() * sizeof(Row)), rows.data(), GL_STREAM_DRAW);
        glBindTexture(GL_TEXTURE_BUFFER, mTable);
        glTexBuffer(GL_TEXTURE_BUFFER, GL_RGBA32F, mRows);
        glEnable(GL_RASTERIZER_DISCARD);
        const bool dark = std::any_of(jobs.begin(), jobs.end(), [](const Job& job) { return !job.lit; });
        if (mOneRun) draw(mBoth, jobs, unit, true, true);
        if (!mOneRun || dark) draw(mPlaces, jobs, unit, true, false);
        if (!mOneRun) draw(mNormals, jobs, unit, false, true);
        glDisable(GL_RASTERIZER_DISCARD);
        for (GLuint i = 0; i < 2; ++i) glBindBufferBase(GL_TRANSFORM_FEEDBACK_BUFFER, i, 0);
        glBindBuffer(GL_TRANSFORM_FEEDBACK_BUFFER, 0);
        glBindVertexArray(mViewer);
        glUseProgram(0);
        glBindTexture(GL_TEXTURE_BUFFER, 0);
        glBindBuffer(GL_TEXTURE_BUFFER, 0);
    }

private:
    bool mAsked = false, mReady = false, mOneRun = false;
    struct Program { GLuint name = 0; GLint table = -1, first = -1; };
    Program mBoth, mPlaces, mNormals;
    GLuint mRows = 0, mTable = 0, mViewer = 0;
    std::size_t mMostRows = 0;

    struct Names { GLuint buffer, layout; };
    // Never freed: meshes may still be let go of while the viewer closes.
    static std::mutex& gate() { static auto* one = new std::mutex; return *one; }
    static std::vector<Names>& gone() { static auto* names = new std::vector<Names>; return *names; }

    void draw(const Program& program, const std::vector<Job>& jobs, GLuint unit, bool places, bool normals)
    {
        constexpr std::size_t stride = 4 * sizeof(float);
        glUseProgram(program.name);
        glUniform1i(program.table, GLint(unit));
        for (const auto& job : jobs)
        {
            if (!job.mesh || !*job.mesh || !job.buffer || !job.span.count) continue;
            if (normals ? !job.lit : mOneRun && job.lit) continue;
            const auto bind = [&job](GLuint slot, std::size_t from)
            {
                glBindBufferRange(GL_TRANSFORM_FEEDBACK_BUFFER, slot, job.buffer, GLintptr(from + stride * job.span.first), GLsizeiptr(stride * job.span.count));
            };
            if (places) bind(0, job.places);
            if (normals) bind(places ? 1 : 0, job.normals);
            glBindVertexArray(job.mesh->mLayout);
            glUniform1i(program.first, GLint(job.row));
            glBeginTransformFeedback(GL_POINTS);
            glDrawArrays(GL_POINTS, GLint(job.span.first), GLsizei(job.span.count));
            glEndTransformFeedback();
        }
    }

    void begin()
    {
        GLint value = 0;
        glGetIntegerv(GL_VERTEX_ARRAY_BINDING, &value);
        mViewer = GLuint(value);
        glGetIntegerv(GL_MAX_TEXTURE_BUFFER_SIZE, &value);
        mMostRows = std::size_t(value > 65536 ? value : 65536) / texels;
        mMostRows = mMostRows < 200000 ? mMostRows : 200000;
        glGenBuffers(1, &mRows);
        glGenTextures(1, &mTable);
    }

    static bool program(Program& out, bool places, bool normals)
    {
        const GLuint code = glCreateShader(GL_VERTEX_SHADER);
        const char* text = shader();
        glShaderSource(code, 1, &text, nullptr);
        glCompileShader(code);
        GLint good = 0;
        glGetShaderiv(code, GL_COMPILE_STATUS, &good);
        if (good)
        {
            out.name = glCreateProgram();
            glAttachShader(out.name, code);
            // Three numbers, then over the one that belongs to the viewer.
            std::vector<const char*> names;
            if (places) names = {"bentPlace", "gl_SkipComponents1"};
            if (places && normals) names.push_back("gl_NextBuffer");
            if (normals) { names.push_back("bentNormal"); names.push_back("gl_SkipComponents1"); }
            glTransformFeedbackVaryings(out.name, GLsizei(names.size()), names.data(), GL_INTERLEAVED_ATTRIBS);
            glLinkProgram(out.name);
            glGetProgramiv(out.name, GL_LINK_STATUS, &good);
        }
        glDeleteShader(code);
        if (!good) return false;
        out.table = glGetUniformLocation(out.name, "rows");
        out.first = glGetUniformLocation(out.name, "first");
        return out.table >= 0 && out.first >= 0;
    }

    bool tried(GLuint unit)
    {
        auto trial = AeloBend::trial();
        const std::size_t count = trial.points.size(), spare = 3;
        // The same table further down, and points that are not its first ones.
        std::vector<Row> rows(7);
        rows.insert(rows.end(), trial.rows.begin(), trial.rows.end());
        std::vector<float> data((count + spare) * 8, 77.f);
        const auto offset = [&](bool normal, std::size_t i) { return (normal ? count + spare : 0) + spare + i; };
        for (int again = 0; again < 64 && glGetError() != GL_NO_ERROR; ++again) {}
        GLuint target = 0;
        glGenBuffers(1, &target);
        glBindBuffer(GL_ARRAY_BUFFER, target);
        glBufferData(GL_ARRAY_BUFFER, GLsizeiptr(data.size() * sizeof(float)), data.data(), GL_DYNAMIC_DRAW);
        const Mesh mesh = load(trial.points);
        constexpr std::size_t stride = 4 * sizeof(float);
        const std::uint32_t from = 5;
        run(rows, {{&mesh, {from, std::uint32_t(count) - from - 2}, 7, target, stride * offset(false, 0), stride * offset(true, 0), true}}, unit);
        glBindBuffer(GL_ARRAY_BUFFER, target);
        glGetBufferSubData(GL_ARRAY_BUFFER, 0, GLsizeiptr(data.size() * sizeof(float)), data.data());
        glBindBuffer(GL_ARRAY_BUFFER, 0);
        glDeleteBuffers(1, &target);
        if (glGetError() != GL_NO_ERROR) return false;
        std::size_t touched = 0;
        for (const float v : data) if (v != 77.f) ++touched;
        for (int normal = 0; normal < 2; ++normal)
            for (std::size_t i = from; i + 2 < count; ++i)
            {
                const float* at = &data[offset(normal != 0, i) * 4];
                const auto& want = normal ? trial.normals[i] : trial.places[i];
                for (int k = 0; k < 3; ++k) if (!(std::abs(at[k] - want[k]) < 1.e-3f)) return false;
                if (at[3] != 77.f) return false;
            }
        return touched <= (count - from - 2) * 6; // And nothing beside them.
    }
};
}
