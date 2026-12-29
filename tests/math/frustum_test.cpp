/*
===========================================================================
  VGLX https://vglx.org
  Copyright © 2024 - Present, Shlomi Nissan
===========================================================================
*/

#include <gtest/gtest.h>
#include <test_helpers.hpp>

#include <vglx/math/frustum.hpp>
#include <vglx/cameras/orthographic_camera.hpp>
#include <vglx/cameras/perspective_camera.hpp>

#pragma region Fixtures

class FrustumTest : public ::testing::Test {
protected:
    static constexpr vglx::Matrix4 perspective_projection = {
        1.0f, 0.0f, 0.0f, 0.0f,
        0.0f, 1.0f, 0.0f, 0.0f,
#ifdef VGLX_DEPTH_NEGATIVE_ONE_TO_ONE
        0.0f, 0.0f, -1.02020204f, -2.02020192f,
#else
        0.0f, 0.0f, -1.01010101f, -1.01010101f,
#endif
        0.0f, 0.0f, -1.0f, 0.0f
    };

    static constexpr vglx::Matrix4 orthographic_projection = {
        1.0f,  0.0f, 0.0f, -0.0f,
        0.0f,  1.0f, 0.0f, 0.0f,
#ifdef VGLX_DEPTH_NEGATIVE_ONE_TO_ONE
        0.0f,  0.0f, -0.0202020f, -1.02020204f,
#else
        0.0f,  0.0f, -0.0101010f, -0.0101010f,
#endif
       -0.0f, -0.0f, 0.0f, 1.0f
    };

    static auto CheckCameraDepth(vglx::Camera& camera, float near, float far) -> void {
        const auto near_clip = camera.projection_matrix * vglx::Vector4 {0.0f, 0.0f, -near, 1.0f};
        const auto far_clip = camera.projection_matrix * vglx::Vector4 {0.0f, 0.0f, -far, 1.0f};
#ifdef VGLX_DEPTH_NEGATIVE_ONE_TO_ONE
        EXPECT_NEAR(near_clip.z / near_clip.w, -1.0f, 1e-6f);
        EXPECT_NEAR(far_clip.z / far_clip.w, 1.0f, 1e-6f);
#else
        EXPECT_NEAR(near_clip.z / near_clip.w, 1.0f, 1e-6f);
        EXPECT_NEAR(far_clip.z / far_clip.w, 0.0f, 1e-6f);
#endif

        const auto frustum = camera.GetFrustum();
        EXPECT_FALSE(frustum.ContainsPoint({0.0f, 0.0f, -near + 0.01f}));
        EXPECT_TRUE(frustum.ContainsPoint({0.0f, 0.0f, -near - 0.01f}));
        EXPECT_TRUE(frustum.ContainsPoint({0.0f, 0.0f, -far + 0.01f}));
        EXPECT_FALSE(frustum.ContainsPoint({0.0f, 0.0f, -far - 0.01f}));
    }
};

#pragma endregion

#pragma region Camera Depth

TEST_F(FrustumTest, PerspectiveCameraDepth) {
    auto camera = vglx::PerspectiveCamera {{.near = 1.0f, .far = 100.0f}};
    CheckCameraDepth(camera, 1.0f, 100.0f);

    camera.SetLens(vglx::math::DegToRad(45.0f), 0.5f, 20.0f);
    camera.Resize(800, 600);
    CheckCameraDepth(camera, 0.5f, 20.0f);
}

#ifndef VGLX_DEPTH_NEGATIVE_ONE_TO_ONE
TEST_F(FrustumTest, PerspectiveCameraDistinguishesDistantDepths) {
    const auto camera = vglx::PerspectiveCamera {{.near = 0.1f, .far = 1'000'000.0f}};
    const auto& projection = camera.projection_matrix;
    const auto closer = projection * vglx::Vector4 {0.0f, 0.0f, -900'000.0f, 1.0f};
    const auto farther = projection * vglx::Vector4 {0.0f, 0.0f, -900'001.0f, 1.0f};

    EXPECT_GT(closer.z / closer.w, farther.z / farther.w);
    EXPECT_GT(farther.z / farther.w, 0.0f);
}

TEST_F(FrustumTest, OrthographicCameraKeepsSphereInsideNearPlaneWithDistantFarPlane) {
    auto camera = vglx::OrthographicCamera {{.near = 0.1f, .far = 1'000'000.0f}};

    for (const float camera_z : {0.0f, 5.0f}) {
        camera.transform.SetPosition({0.0f, 0.0f, camera_z});
        camera.UpdateViewMatrix();
        const auto frustum = camera.GetFrustum();

        EXPECT_TRUE(frustum.IntersectsWithSphere({{0.0f, 0.0f, camera_z - 0.11f}, 0.002f}));
        EXPECT_FALSE(frustum.IntersectsWithSphere({{0.0f, 0.0f, camera_z + 1.0f}, 0.002f}));
    }
}
#endif

TEST_F(FrustumTest, OrthographicCameraDepth) {
    auto camera = vglx::OrthographicCamera {{.near = 1.0f, .far = 100.0f}};
    CheckCameraDepth(camera, 1.0f, 100.0f);

    camera.SetLens({.near = 0.5f, .far = 20.0f});
    camera.Resize(800, 600);
    CheckCameraDepth(camera, 0.5f, 20.0f);
}

#pragma endregion

#pragma region Contains Point

TEST_F(FrustumTest, ContainsPointWithOrthographicCamera) {
    constexpr auto frustum = vglx::Frustum(orthographic_projection);

    EXPECT_FALSE(frustum.ContainsPoint({-1.1f, -1.1f, -1.001f}));
    EXPECT_FALSE(frustum.ContainsPoint({-1.1f, -1.1f, -100.1f}));
    EXPECT_FALSE(frustum.ContainsPoint({0.0f, 0.0f, -101.0f}));
    EXPECT_FALSE(frustum.ContainsPoint({0.0f, 0.0f, 0.0f}));
    EXPECT_FALSE(frustum.ContainsPoint({1.1f, 1.1f, -1.001f}));
    EXPECT_FALSE(frustum.ContainsPoint({1.1f, 1.1f, -100.1f}));
    EXPECT_TRUE(frustum.ContainsPoint({-1.0f, -1.0f, -1.001f}));
    EXPECT_TRUE(frustum.ContainsPoint({-1.0f, -1.0f, -100.0f}));
    EXPECT_TRUE(frustum.ContainsPoint({0.0f, 0.0f, -1.001f}));
    EXPECT_TRUE(frustum.ContainsPoint({0.0f, 0.0f, -100.0f}));
    EXPECT_TRUE(frustum.ContainsPoint({0.0f, 0.0f, -50.0f}));
    EXPECT_TRUE(frustum.ContainsPoint({1.0f, 1.0f, -1.001f}));
    EXPECT_TRUE(frustum.ContainsPoint({1.0f, 1.0f, -100.0f}));

    static_assert(!frustum.ContainsPoint({-1.1f, -1.1f, -1.001f}));
    static_assert(!frustum.ContainsPoint({-1.1f, -1.1f, -100.1f}));
    static_assert(!frustum.ContainsPoint({0.0f, 0.0f, -101.0f}));
    static_assert(!frustum.ContainsPoint({0.0f, 0.0f, 0.0f}));
    static_assert(!frustum.ContainsPoint({1.1f, 1.1f, -1.001f}));
    static_assert(!frustum.ContainsPoint({1.1f, 1.1f, -100.1f}));
    static_assert(frustum.ContainsPoint({-1.0f, -1.0f, -1.001f}));
    static_assert(frustum.ContainsPoint({-1.0f, -1.0f, -100.0f}));
    static_assert(frustum.ContainsPoint({0.0f, 0.0f, -1.001f}));
    static_assert(frustum.ContainsPoint({0.0f, 0.0f, -100.0f}));
    static_assert(frustum.ContainsPoint({0.0f, 0.0f, -50.0f}));
    static_assert(frustum.ContainsPoint({1.0f, 1.0f, -1.001f}));
    static_assert(frustum.ContainsPoint({1.0f, 1.0f, -100.0f}));
}

TEST_F(FrustumTest, ContainsPointWithPerspectiveCamera) {
    constexpr auto frustum = vglx::Frustum(perspective_projection);

    EXPECT_FALSE(frustum.ContainsPoint({-1.1f, -1.1f, -1.001f}));
    EXPECT_FALSE(frustum.ContainsPoint({-100.1f, -100.1f, -100.1f}));
    EXPECT_FALSE(frustum.ContainsPoint({0.0f, 0.0f, -101.0f}));
    EXPECT_FALSE(frustum.ContainsPoint({0.0f, 0.0f, 0.0f}));
    EXPECT_FALSE(frustum.ContainsPoint({1.1f, 1.1f, -1.001f}));
    EXPECT_FALSE(frustum.ContainsPoint({100.1f, 100.1f, -100.1f}));
    EXPECT_TRUE(frustum.ContainsPoint({-1.0f, -1.0f, -1.001f}));
    EXPECT_TRUE(frustum.ContainsPoint({-99.999f, -99.999f, -99.999f}));
    EXPECT_TRUE(frustum.ContainsPoint({0.0f, 0.0f, -1.001f}));
    EXPECT_TRUE(frustum.ContainsPoint({0.0f, 0.0f, -50.0f}));
    EXPECT_TRUE(frustum.ContainsPoint({0.0f, 0.0f, -99.999f}));
    EXPECT_TRUE(frustum.ContainsPoint({1.0f, 1.0f, -1.001f}));
    EXPECT_TRUE(frustum.ContainsPoint({99.999f, 99.999f, -99.999f}));

    static_assert(!frustum.ContainsPoint({-1.1f, -1.1f, -1.001f}));
    static_assert(!frustum.ContainsPoint({-100.1f, -100.1f, -100.1f}));
    static_assert(!frustum.ContainsPoint({0.0f, 0.0f, -101.0f}));
    static_assert(!frustum.ContainsPoint({0.0f, 0.0f, 0.0f}));
    static_assert(!frustum.ContainsPoint({1.1f, 1.1f, -1.001f}));
    static_assert(!frustum.ContainsPoint({100.1f, 100.1f, -100.1f}));
    static_assert(frustum.ContainsPoint({-1.0f, -1.0f, -1.001f}));
    static_assert(frustum.ContainsPoint({-99.999f, -99.999f, -99.999f}));
    static_assert(frustum.ContainsPoint({0.0f, 0.0f, -1.001f}));
    static_assert(frustum.ContainsPoint({0.0f, 0.0f, -50.0f}));
    static_assert(frustum.ContainsPoint({0.0f, 0.0f, -99.999f}));
    static_assert(frustum.ContainsPoint({1.0f, 1.0f, -1.001f}));
    static_assert(frustum.ContainsPoint({99.999f, 99.999f, -99.999f}));
}

#pragma endregion

#pragma region Intersections

TEST_F(FrustumTest, IntersectsWithSphere) {
    constexpr auto frustum = vglx::Frustum(perspective_projection);

    constexpr auto s1 = vglx::Sphere {vglx::Vector3::Zero(), 0.5f};
    EXPECT_FALSE(frustum.IntersectsWithSphere(s1));
    static_assert(!frustum.IntersectsWithSphere(s1));

    constexpr auto s2 = vglx::Sphere {vglx::Vector3 {-0.5f}, 0.5f};
    EXPECT_TRUE(frustum.IntersectsWithSphere(s2));
    static_assert(frustum.IntersectsWithSphere(s2));
}

TEST_F(FrustumTest, IntersectsWithBox3) {
    constexpr auto frustum = vglx::Frustum(perspective_projection);

    constexpr auto b1 = vglx::Box3 {vglx::Vector3::Zero(), 1.0f};
    EXPECT_FALSE(frustum.IntersectsWithBox3(b1));
    static_assert(!frustum.IntersectsWithBox3(b1));

    constexpr auto b2 = vglx::Box3 {vglx::Vector3 {-1.0f}, 1.0f};
    EXPECT_TRUE(frustum.IntersectsWithBox3(b2));
    static_assert(frustum.IntersectsWithBox3(b2));
}

#pragma endregion
