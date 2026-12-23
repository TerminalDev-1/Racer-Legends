#pragma once
// Port of facade.js: walls with rooms behind their windows, and masonry.
#include "../engine/graphics.hpp"

// Light from the street lamps at any point in town. The lamps stand on the
// same pattern in every block, so nothing has to be passed to the shader.
std::string lampLight();
T::Mat facade(const T::Ref<double>& phase, const T::Ref<T::Vector3>& sunDir, const T::Ref<double>& clock);
T::Mat masonry(const T::Ref<double>& phase, const T::Ref<T::Vector3>& sunDir);
T::Geometry hip();
