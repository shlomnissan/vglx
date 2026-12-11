/*
===========================================================================
  VGLX https://vglx.org
  Copyright © 2024 - Present, Shlomi Nissan
===========================================================================
*/

#include "renderer/gl/gl_framebuffers.hpp"

#include "vglx/core/render_target.hpp"

#include "renderer/gl/gl_textures.hpp"
#include "utilities/logger.hpp"

#include <algorithm>

namespace vglx {

namespace {

constexpr GLenum kDepthStencilFormat = GL_DEPTH24_STENCIL8;

auto unbind_buffers() -> void {
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    glBindTexture(GL_TEXTURE_2D, 0);
    glBindRenderbuffer(GL_RENDERBUFFER, 0);
}

}

auto GLFramebuffers::CreateFramebuffer(RenderTarget* target) -> GLFramebuffer {
    auto framebuffer = GLFramebuffer { .fbo = 0 };

    framebuffer.color_attachment = textures_.GetTextureId(target->GetTexture());
    if (framebuffer.color_attachment == 0) {
        Logger::Log(LogLevel::Error, "Failed to create framebuffer object {}", *target);
        return framebuffer;
    }

    glGenFramebuffers(1, &framebuffer.fbo);
    glBindFramebuffer(GL_FRAMEBUFFER, framebuffer.fbo);

    glFramebufferTexture2D(
        GL_FRAMEBUFFER,
        GL_COLOR_ATTACHMENT0,
        GL_TEXTURE_2D,
        framebuffer.color_attachment,
        0
    );

    if (target->has_depth) {
        glGenRenderbuffers(1, &framebuffer.depth_attachment);
        glBindRenderbuffer(GL_RENDERBUFFER, framebuffer.depth_attachment);
        glRenderbufferStorage(
            GL_RENDERBUFFER,
            kDepthStencilFormat,
            target->width,
            target->height
        );

        glFramebufferRenderbuffer(
            GL_FRAMEBUFFER,
            GL_DEPTH_STENCIL_ATTACHMENT,
            GL_RENDERBUFFER,
            framebuffer.depth_attachment
        );
    }

    if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE) {
        Logger::Log(LogLevel::Error, "Failed to create framebuffer object {}", *target);

        if (framebuffer.fbo) glDeleteFramebuffers(1, &framebuffer.fbo);
        if (framebuffer.depth_attachment) glDeleteRenderbuffers(1, &framebuffer.depth_attachment);
        unbind_buffers();
        textures_.Reset();

        return GLFramebuffer { .fbo = 0 };
    }

    cache_.emplace_back(target->UUID(), framebuffer);

    target->OnDispose([this, alive = std::weak_ptr(alive_), name = target->DisplayName()](const std::string& target_uuid) {
        if (alive.expired()) return;
        auto it = std::ranges::find(cache_, target_uuid, &std::pair<std::string, GLFramebuffer>::first);
        if (it != cache_.end()) {
            DisposeFramebuffer(it->second);
            cache_.erase(it);
            Logger::Log(LogLevel::Debug, "Framebuffer object cleared {}", name);
        }
    });

    unbind_buffers();
    textures_.Reset();

    return framebuffer;
}

auto GLFramebuffers::GetFramebuffer(const std::string& uuid) -> GLFramebuffer* {
    auto it = std::ranges::find(cache_, uuid, &std::pair<std::string, GLFramebuffer>::first);
    return it != cache_.end() ? &it->second : nullptr;
}

auto GLFramebuffers::Begin(RenderTarget* target) -> void {
    if (target->Disposed()) {
        const auto& name = target->DisplayName();
        Logger::Log(LogLevel::Error, "Failed to bind render target {}. Render target marked as disposed", name);
        return;
    }

    auto* existing = GetFramebuffer(target->UUID());
    auto framebuffer = existing != nullptr ? *existing : CreateFramebuffer(target);
    if (framebuffer.fbo == 0) {
        return;
    }

    glBindFramebuffer(GL_FRAMEBUFFER, framebuffer.fbo);
    glViewport(0, 0, target->width, target->height);
}

auto GLFramebuffers::End(RenderTarget* target) -> void {
    if (target->enable_readback && !target->Disposed()) {
        if (auto* framebuffer = GetFramebuffer(target->UUID())) {
            auto format = to_gl_tex_format(target->format);
            glBindTexture(GL_TEXTURE_2D, framebuffer->color_attachment);
            glGetTexImage(GL_TEXTURE_2D, 0, format.source_format, format.type, target->color_data_.data());
            target->has_readback_ = true;
            textures_.Reset();
        }
    }

    glBindFramebuffer(GL_FRAMEBUFFER, 0);
}

auto GLFramebuffers::DisposeFramebuffer(GLFramebuffer& framebuffer) -> void {
    if (framebuffer.fbo) glDeleteFramebuffers(1, &framebuffer.fbo);
    if (framebuffer.depth_attachment) glDeleteRenderbuffers(1, &framebuffer.depth_attachment);

    framebuffer.fbo = 0;
    framebuffer.color_attachment = 0;
    framebuffer.depth_attachment = 0;
}

GLFramebuffers::~GLFramebuffers() {
    for (auto& [_, framebuffer] : cache_) {
        DisposeFramebuffer(framebuffer);
    }
}

}
