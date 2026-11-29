#include "host/ps4_gl.h"

#ifdef __PS4__

#include "host/ps4_trace.h"

#include <orbis/Pigletv2VSH.h>
#include <orbis/Sysmodule.h>
#include <orbis/SystemService.h>
#include <orbis/libkernel.h>

#include <cmath>
#include <cstdio>
#include <cstring>
#include <iostream>
#include <string>

namespace gh2::ps4_gl
{
    namespace
    {
        EGLDisplay s_display = EGL_NO_DISPLAY;
        EGLSurface s_surface = EGL_NO_SURFACE;
        EGLContext s_context = EGL_NO_CONTEXT;
        uint32_t s_width = 0, s_height = 0;
        GLuint s_program = 0;
        GLint s_position = -1, s_color = -1;

        void say(const char *what, const char *detail = nullptr)
        {
            std::cerr << "[gl] " << what << (detail ? ": " : "") << (detail ? detail : "") << std::endl;
            ps4::trace(what, detail);
        }

        void sayHex(const char *what, uint32_t value)
        {
            char hex[16];
            std::snprintf(hex, sizeof hex, "0x%x", value);
            say(what, hex);
        }

        // From the sandbox's own /<word>/common/lib, as the system's are
        // reached from an app.
        int loadModule(const char *name)
        {
            const std::string path = std::string("/") + sceKernelGetFsSandboxRandomWord() + "/common/lib/" + name;
            int started = 0;
            const int handle = static_cast<int>(sceKernelLoadStartModule(path.c_str(), 0, nullptr, 0, nullptr, &started));
            if (handle < 0)
                sayHex((std::string("could not load ") + name).c_str(), static_cast<uint32_t>(handle));
            else
                say("loaded", name);
            return handle;
        }

        // The system's precompiled shaders (libScePrecompiledShaders), listed
        // by name in the log: what can be drawn with no compiler.
        struct ShaderBlob
        {
            char *name;
            unsigned char hash[16];
            uint64_t length;
            unsigned char *code;
        };

        void listPrecompiledShaders()
        {
            const int handle = loadModule("libScePrecompiledShaders.sprx");
            ShaderBlob *entries = nullptr;
            if (handle < 0 ||
                sceKernelDlsym(handle, "scePrecompiledShaderEntries", reinterpret_cast<void **>(&entries)) != 0 ||
                !entries)
            {
                say("no table of precompiled shaders");
                return;
            }
            int count = 0;
            for (ShaderBlob *entry = entries; entry->name && count < 400; ++entry, ++count)
                std::cerr << "[gl] precompiled shader " << entry->name << " (" << entry->length << " bytes)"
                          << std::endl;
            say("precompiled shaders listed", std::to_string(count).c_str());
        }

        GLuint compile(GLenum kind, const char *source)
        {
            const GLuint shader = glCreateShader(kind);
            glShaderSource(shader, 1, &source, nullptr);
            glCompileShader(shader);
            GLint done = 0;
            glGetShaderiv(shader, GL_COMPILE_STATUS, &done);
            if (!done)
            {
                char log[512] = {};
                glGetShaderInfoLog(shader, sizeof log - 1, nullptr, log);
                say(kind == GL_VERTEX_SHADER ? "vertex shader would not compile" : "fragment shader would not compile",
                    log);
                glDeleteShader(shader);
                return 0;
            }
            return shader;
        }

        bool makeTestProgram()
        {
            static const char *const kVertex =
                "attribute vec2 a_position;\n"
                "attribute vec3 a_color;\n"
                "varying vec3 v_color;\n"
                "void main() { v_color = a_color; gl_Position = vec4(a_position, 0.0, 1.0); }\n";
            static const char *const kFragment =
                "precision mediump float;\n"
                "varying vec3 v_color;\n"
                "void main() { gl_FragColor = vec4(v_color, 1.0); }\n";
            const GLuint vertex = compile(GL_VERTEX_SHADER, kVertex);
            const GLuint fragment = compile(GL_FRAGMENT_SHADER, kFragment);
            if (!vertex || !fragment)
                return false;
            s_program = glCreateProgram();
            glAttachShader(s_program, vertex);
            glAttachShader(s_program, fragment);
            glLinkProgram(s_program);
            GLint linked = 0;
            glGetProgramiv(s_program, GL_LINK_STATUS, &linked);
            glDeleteShader(vertex);
            glDeleteShader(fragment);
            if (!linked)
            {
                char log[512] = {};
                glGetProgramInfoLog(s_program, sizeof log - 1, nullptr, log);
                say("shaders would not link", log);
                return false;
            }
            s_position = glGetAttribLocation(s_program, "a_position");
            s_color = glGetAttribLocation(s_program, "a_color");
            say("shaders compiled at run time");
            return true;
        }
    }

    bool isOpen() { return s_context != EGL_NO_CONTEXT; }

    bool open(uint32_t width, uint32_t height)
    {
        // Once: the frontend asks again what main opened, or found it could not.
        static bool s_tried = false;
        if (s_tried)
            return isOpen();
        s_tried = true;
        s_width = width;
        s_height = height;
        {
            off_t start = 0;
            size_t largest = 0;
            // OpenOrbis declares it with values where libkernel takes pointers.
            using Available = int (*)(off_t, off_t, size_t, off_t *, size_t *);
            reinterpret_cast<Available>(&sceKernelAvailableDirectMemorySize)(
                0, static_cast<off_t>(sceKernelGetDirectMemorySize()), 0, &start, &largest);
            say("direct memory", (std::to_string(sceKernelGetDirectMemorySize() >> 20) + " MB in all, the largest free block " +
                                  std::to_string(largest >> 20) + " MB, " + std::to_string(ps4::directMemoryInUse() >> 20) +
                                  " MB taken by malloc")
                                     .c_str());
        }
        if (loadModule("libScePigletv2VSH.sprx") < 0)
            return false;
        // Piglet's GLSL compiler, which a retail system may not have (13.52
        // has none): without it, only the system's precompiled shaders.
        const bool compiler = loadModule("libSceShaccVSH.sprx") >= 0;
        listPrecompiledShaders();

        OrbisPglConfig config;
        std::memset(&config, 0, sizeof config);
        config.size = sizeof config;
        config.flags = ORBIS_PGL_FLAGS_USE_COMPOSITE_EXT | ORBIS_PGL_FLAGS_USE_FLEXIBLE_MEMORY | 0x60;
        config.processOrder = 1;
        // Far below OpenOrbis' sample's 250 + 170 MB of flexible memory,
        // which the game, with under 300 MB of it free, cannot give.
        config.systemSharedMemorySize = 32u * 1024u * 1024u;
        config.videoSharedMemorySize = 256u * 1024u * 1024u;
        config.maxMappedFlexibleMemory = 64u * 1024u * 1024u;
        config.drawCommandBufferSize = 1u * 1024u * 1024u;
        config.lcueResourceBufferSize = 1u * 1024u * 1024u;
        config.dbgPosCmd_0x40 = width;
        config.dbgPosCmd_0x44 = height;
        config.unk_0x5C = 2;
        if (!scePigletSetConfigurationVSH(&config))
        {
            say("scePigletSetConfigurationVSH failed");
            return false;
        }

        say("Piglet configured", (std::to_string(ps4::flexibleMemoryFree() >> 20) + " MB of flexible memory free").c_str());
        s_display = eglGetDisplay(EGL_DEFAULT_DISPLAY);
        if (s_display == EGL_NO_DISPLAY)
        {
            sayHex("eglGetDisplay gave none", static_cast<uint32_t>(eglGetError()));
            return false;
        }
        EGLint major = 0, minor = 0;
        if (!eglInitialize(s_display, &major, &minor))
        {
            sayHex("eglInitialize failed", static_cast<uint32_t>(eglGetError()));
            return false;
        }
        eglBindAPI(EGL_OPENGL_ES_API);
        const EGLint attributes[] = {EGL_RED_SIZE, 8, EGL_GREEN_SIZE, 8, EGL_BLUE_SIZE, 8, EGL_ALPHA_SIZE, 8,
                                     EGL_DEPTH_SIZE, 24, EGL_STENCIL_SIZE, 8, EGL_RENDERABLE_TYPE, EGL_OPENGL_ES2_BIT,
                                     EGL_SURFACE_TYPE, EGL_WINDOW_BIT, EGL_NONE};
        EGLConfig chosen{};
        EGLint configs = 0;
        if (!eglChooseConfig(s_display, attributes, &chosen, 1, &configs) || configs < 1)
        {
            sayHex("eglChooseConfig found none", static_cast<uint32_t>(eglGetError()));
            return false;
        }
        OrbisPglWindow window{0, width, height};
        const EGLint surfaceAttributes[] = {EGL_RENDER_BUFFER, EGL_BACK_BUFFER, EGL_NONE};
        s_surface = eglCreateWindowSurface(s_display, chosen, &window, surfaceAttributes);
        const EGLint contextAttributes[] = {EGL_CONTEXT_CLIENT_VERSION, 2, EGL_NONE};
        s_context = eglCreateContext(s_display, chosen, EGL_NO_CONTEXT, contextAttributes);
        if (s_surface == EGL_NO_SURFACE || s_context == EGL_NO_CONTEXT ||
            !eglMakeCurrent(s_display, s_surface, s_surface, s_context))
        {
            sayHex("the EGL surface or context failed", static_cast<uint32_t>(eglGetError()));
            return false;
        }
        // Presented at the display's rate, as the PC's FIFO swapchain does.
        eglSwapInterval(s_display, 1);
        say("GL_VERSION", reinterpret_cast<const char *>(glGetString(GL_VERSION)));
        say("GL_RENDERER", reinterpret_cast<const char *>(glGetString(GL_RENDERER)));

        // The system's splash screen stays over the picture until hidden.
        sceSysmoduleLoadModuleInternal(ORBIS_SYSMODULE_INTERNAL_SYSTEM_SERVICE);
        sceSystemServiceHideSplashScreen();

        if (!compiler || !makeTestProgram())
            say("no run-time shaders: the test shows its colour alone");
        return true;
    }

    void testFrame(uint64_t frame)
    {
        if (s_display == EGL_NO_DISPLAY)
            return;
        const float t = static_cast<float>(frame) / 60.0f;
        glViewport(0, 0, static_cast<GLsizei>(s_width), static_cast<GLsizei>(s_height));
        glClearColor(0.15f + 0.15f * std::sin(t), 0.1f, 0.25f + 0.2f * std::sin(t * 0.7f), 1.0f);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
        if (s_program)
        {
            const float c = std::cos(t), s = std::sin(t);
            const float corners[3][2] = {{0.0f, 0.6f}, {-0.52f, -0.3f}, {0.52f, -0.3f}};
            GLfloat vertices[3 * 5];
            static const float kColors[3][3] = {{0.0f, 0.8f, 0.2f}, {0.9f, 0.1f, 0.1f}, {1.0f, 0.85f, 0.0f}};
            for (int v = 0; v < 3; ++v)
            {
                // Turning, and squeezed to the 16:9 screen's shape.
                vertices[v * 5 + 0] = (corners[v][0] * c - corners[v][1] * s) * 9.0f / 16.0f;
                vertices[v * 5 + 1] = corners[v][0] * s + corners[v][1] * c;
                vertices[v * 5 + 2] = kColors[v][0];
                vertices[v * 5 + 3] = kColors[v][1];
                vertices[v * 5 + 4] = kColors[v][2];
            }
            glUseProgram(s_program);
            glBindBuffer(GL_ARRAY_BUFFER, 0);
            glVertexAttribPointer(static_cast<GLuint>(s_position), 2, GL_FLOAT, GL_FALSE, 5 * sizeof(GLfloat), vertices);
            glVertexAttribPointer(static_cast<GLuint>(s_color), 3, GL_FLOAT, GL_FALSE, 5 * sizeof(GLfloat), vertices + 2);
            glEnableVertexAttribArray(static_cast<GLuint>(s_position));
            glEnableVertexAttribArray(static_cast<GLuint>(s_color));
            glDrawArrays(GL_TRIANGLES, 0, 3);
        }
        if (!eglSwapBuffers(s_display, s_surface))
        {
            static bool told = false;
            if (!told)
                sayHex("eglSwapBuffers failed", static_cast<uint32_t>(eglGetError()));
            told = true;
        }
    }

    void close()
    {
        if (s_display == EGL_NO_DISPLAY)
            return;
        eglMakeCurrent(s_display, EGL_NO_SURFACE, EGL_NO_SURFACE, EGL_NO_CONTEXT);
        if (s_context != EGL_NO_CONTEXT)
            eglDestroyContext(s_display, s_context);
        if (s_surface != EGL_NO_SURFACE)
            eglDestroySurface(s_display, s_surface);
        eglTerminate(s_display);
        s_display = EGL_NO_DISPLAY;
        s_surface = EGL_NO_SURFACE;
        s_context = EGL_NO_CONTEXT;
    }
}

#endif
