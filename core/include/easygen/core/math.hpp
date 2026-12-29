#pragma once

#include "easygen/core/map.hpp"

#include <algorithm>
#include <cmath>

namespace easygen
{
	inline Vec3 operator+(const Vec3& a, const Vec3& b)
	{
		return Vec3{ a.x + b.x, a.y + b.y, a.z + b.z };
	}

	inline Vec3 operator-(const Vec3& a, const Vec3& b)
	{
		return Vec3{ a.x - b.x, a.y - b.y, a.z - b.z };
	}

	inline Vec3 operator-(const Vec3& a)
	{
		return Vec3{ -a.x, -a.y, -a.z };
	}

	inline Vec3 operator*(const Vec3& a, double scale)
	{
		return Vec3{ a.x * scale, a.y * scale, a.z * scale };
	}

	inline Vec3 operator*(double scale, const Vec3& a)
	{
		return a * scale;
	}

	inline Vec3 operator/(const Vec3& a, double scale)
	{
		return Vec3{ a.x / scale, a.y / scale, a.z / scale };
	}

	inline Vec3& operator+=(Vec3& a, const Vec3& b)
	{
		a.x += b.x;
		a.y += b.y;
		a.z += b.z;
		return a;
	}

	inline Vec3& operator-=(Vec3& a, const Vec3& b)
	{
		a.x -= b.x;
		a.y -= b.y;
		a.z -= b.z;
		return a;
	}

	inline double dot(const Vec3& a, const Vec3& b)
	{
		return a.x * b.x + a.y * b.y + a.z * b.z;
	}

	inline Vec3 cross(const Vec3& a, const Vec3& b)
	{
		return Vec3{
			a.y * b.z - a.z * b.y,
			a.z * b.x - a.x * b.z,
			a.x * b.y - a.y * b.x
		};
	}

	inline double lengthSquared(const Vec3& value)
	{
		return dot(value, value);
	}

	inline double length(const Vec3& value)
	{
		return std::sqrt(lengthSquared(value));
	}

	inline Vec3 normalize(const Vec3& value)
	{
		const double len = length(value);
		return len > 0.0 ? value / len : Vec3{};
	}

	inline double clamp(double value, double low, double high)
	{
		return std::max(low, std::min(high, value));
	}
}
