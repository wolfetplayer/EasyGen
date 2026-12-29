#pragma once

#include "easygen/core/map.hpp"

namespace easygen::editor
{
	struct FlyCamera
	{
		Vec3   position;
		double yaw = 2.30;
		double pitch = -0.55;
		double fovY = 50.0;
		double nearPlane = 1.0;
		double farPlane = 100000.0;

		Vec3 forward() const;
		Vec3 right() const;
		Vec3 up() const;
		void look(double dx, double dy);
		void pan(double dx, double dy, double scale);
		void moveForward(double amount);
		void moveRight(double amount);
		void moveUp(double amount);
		void fit(const Vec3& minBounds, const Vec3& maxBounds);
	};
}
