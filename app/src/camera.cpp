#include "camera.hpp"

#include "easygen/core/math.hpp"

#include <algorithm>
#include <cmath>

namespace easygen::editor
{
	Vec3 FlyCamera::forward() const
	{
		const double cosPitch = std::cos(pitch);
		return Vec3{
			cosPitch * std::cos(yaw),
			cosPitch * std::sin(yaw),
			std::sin(pitch)
		};
	}

	Vec3 FlyCamera::right() const
	{
		return normalize(cross(forward(), Vec3{ 0.0, 0.0, 1.0 }));
	}

	Vec3 FlyCamera::up() const
	{
		return normalize(cross(right(), forward()));
	}

	void FlyCamera::look(double dx, double dy)
	{
		yaw -= dx * 0.005;
		pitch = clamp(pitch - dy * 0.005, -1.45, 1.45);
	}

	void FlyCamera::pan(double dx, double dy, double scale)
	{
		position -= right() * (dx * scale);
		position += up() * (dy * scale);
	}

	void FlyCamera::moveForward(double amount)
	{
		position += forward() * amount;
	}

	void FlyCamera::moveRight(double amount)
	{
		position += right() * amount;
	}

	void FlyCamera::moveUp(double amount)
	{
		position.z += amount;
	}

	void FlyCamera::fit(const Vec3& minBounds, const Vec3& maxBounds)
	{
		const Vec3 target = (minBounds + maxBounds) * 0.5;
		const Vec3 extent = maxBounds - minBounds;
		const double size = std::max({ extent.x, extent.y, extent.z, 64.0 });
		const double distance = std::max(200.0, size * 1.15);
		yaw = 2.30;
		pitch = -0.55;
		position = target - forward() * distance;
		nearPlane = std::max(0.5, distance * 0.0005);
		farPlane = std::max(100000.0, distance * 20.0);
	}
}
