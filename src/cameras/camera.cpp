/*
===========================================================================
  VGLX https://vglx.org
  Copyright © 2024 - Present, Shlomi Nissan
===========================================================================
*/

#include "vglx/cameras/camera.hpp"

#include "vglx/math/matrix3.hpp"

namespace vglx {

auto Camera::UpdateViewMatrix() -> void {
    view_matrix = Inverse(GetWorldTransform());
    view_mirrored = Determinant(Matrix3 {view_matrix}) < 0.0f;
}

auto Camera::GetFrustum() -> Frustum {
    return Frustum {projection_matrix * view_matrix};
}

auto Camera::LookAt(const Vector3& target) -> void {
    transform.LookAt(target, GetWorldPosition(), up);
}

}