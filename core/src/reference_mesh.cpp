#include "easygen/core/reference_mesh.hpp"

#include "easygen/core/math.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <cstdint>
#include <limits>
#include <utility>

namespace easygen
{
	namespace
	{
		constexpr double kPlaneEpsilon = 0.1;
		constexpr double kVertexEpsilon = 1e-6;

		struct Plane
		{
			Vec3   normal;
			double distance = 0.0;
		};

		std::string lower(std::string value)
		{
			for (char& c : value)
			{
				if (c >= 'A' && c <= 'Z')
				{
					c = static_cast<char>(c - 'A' + 'a');
				}
			}
			return value;
		}

		std::array<float, 3> shaderColor(const std::string& shader)
		{
			static const std::array<std::array<float, 3>, 10> palette = {{
				{{ 0.56f, 0.47f, 0.35f }},
				{{ 0.45f, 0.50f, 0.55f }},
				{{ 0.52f, 0.38f, 0.32f }},
				{{ 0.40f, 0.48f, 0.38f }},
				{{ 0.58f, 0.52f, 0.42f }},
				{{ 0.42f, 0.44f, 0.54f }},
				{{ 0.55f, 0.43f, 0.42f }},
				{{ 0.47f, 0.53f, 0.47f }},
				{{ 0.60f, 0.55f, 0.45f }},
				{{ 0.38f, 0.43f, 0.50f }}
			}};

			std::uint32_t hash = 2166136261u;
			for (const unsigned char c : shader)
			{
				hash ^= c;
				hash *= 16777619u;
			}
			return palette[hash % palette.size()];
		}

		bool makePlane(const BrushPlane& source, Plane& plane)
		{
			const Vec3& a = source.points[0];
			const Vec3& b = source.points[1];
			const Vec3& c = source.points[2];
			const Vec3  normal = normalize(cross(c - a, b - a));
			if (lengthSquared(normal) < 1e-12)
			{
				return false;
			}
			plane.normal = normal;
			plane.distance = dot(normal, a);
			return true;
		}

		bool intersectPlanes(const Plane& a, const Plane& b, const Plane& c, Vec3& point)
		{
			const Vec3   bc = cross(b.normal, c.normal);
			const double determinant = dot(a.normal, bc);
			if (std::fabs(determinant) < 1e-9)
			{
				return false;
			}
			point = (bc * a.distance +
			         cross(c.normal, a.normal) * b.distance +
			         cross(a.normal, b.normal) * c.distance) / determinant;
			return true;
		}

		bool containsPoint(const std::vector<Plane>& planes, const Vec3& point)
		{
			for (const Plane& plane : planes)
			{
				if (dot(plane.normal, point) > plane.distance + kPlaneEpsilon)
				{
					return false;
				}
			}
			return true;
		}

		void addUnique(std::vector<Vec3>& points, const Vec3& point)
		{
			for (const Vec3& existing : points)
			{
				if (lengthSquared(existing - point) < kVertexEpsilon)
				{
					return;
				}
			}
			points.push_back(point);
		}

		void sortFaceVertices(std::vector<Vec3>& vertices, const Plane& plane)
		{
			Vec3 center;
			for (const Vec3& vertex : vertices)
			{
				center += vertex;
			}
			center = center / static_cast<double>(vertices.size());

			const Vec3 axis = std::fabs(plane.normal.z) < 0.9 ? Vec3{ 0.0, 0.0, 1.0 } : Vec3{ 1.0, 0.0, 0.0 };
			const Vec3 u = normalize(cross(plane.normal, axis));
			const Vec3 v = cross(plane.normal, u);

			std::sort(vertices.begin(), vertices.end(), [&](const Vec3& a, const Vec3& b) {
				const Vec3 da = a - center;
				const Vec3 db = b - center;
				return std::atan2(dot(da, v), dot(da, u)) < std::atan2(dot(db, v), dot(db, u));
			});
		}

		bool tessellateBrush(const Brush& brush, std::vector<ReferenceTriangle>& triangles, std::size_t& triangleCount)
		{
			std::vector<Plane> planes;
			planes.reserve(brush.planes.size());
			for (const BrushPlane& source : brush.planes)
			{
				Plane plane;
				if (makePlane(source, plane))
				{
					planes.push_back(plane);
				}
			}
			if (planes.size() < 4)
			{
				return false;
			}

			std::vector<Vec3> vertices;
			for (std::size_t i = 0; i < planes.size(); ++i)
			{
				for (std::size_t j = i + 1; j < planes.size(); ++j)
				{
					for (std::size_t k = j + 1; k < planes.size(); ++k)
					{
						Vec3 point;
						if (intersectPlanes(planes[i], planes[j], planes[k], point) && containsPoint(planes, point))
						{
							addUnique(vertices, point);
						}
					}
				}
			}
			if (vertices.size() < 4)
			{
				return false;
			}

			const std::size_t before = triangles.size();
			for (const BrushPlane& source : brush.planes)
			{
				Plane plane;
				if (!makePlane(source, plane))
				{
					continue;
				}

				std::vector<Vec3> face;
				for (const Vec3& vertex : vertices)
				{
					if (std::fabs(dot(plane.normal, vertex) - plane.distance) <= kPlaneEpsilon)
					{
						face.push_back(vertex);
					}
				}
				if (face.size() < 3)
				{
					continue;
				}

				sortFaceVertices(face, plane);
				const std::array<float, 3> color = shaderColor(source.texture);
				const bool utility = isUtilityShader(source.texture);
				for (std::size_t i = 1; i + 1 < face.size(); ++i)
				{
					ReferenceTriangle triangle;
					triangle.a = face[0];
					triangle.b = face[i];
					triangle.c = face[i + 1];
					triangle.normal = plane.normal;
					triangle.color = color;
					triangle.shader = source.texture;
					triangle.utility = utility;
					triangles.push_back(std::move(triangle));
				}
			}

			triangleCount = triangles.size() - before;
			return triangleCount > 0;
		}

		double binomial(int n, int k)
		{
			if (k < 0 || k > n)
			{
				return 0.0;
			}
			double result = 1.0;
			for (int i = 1; i <= k; ++i)
			{
				result = result * (n - k + i) / i;
			}
			return result;
		}

		double bernstein(int degree, int index, double t)
		{
			return binomial(degree, index) * std::pow(t, index) * std::pow(1.0 - t, degree - index);
		}

		Vec3 evaluatePatch(const Patch& patch, double u, double v)
		{
			Vec3 result;
			const int degreeU = patch.width - 1;
			const int degreeV = patch.height - 1;
			for (int row = 0; row < patch.height; ++row)
			{
				const double weightV = bernstein(degreeV, row, v);
				for (int column = 0; column < patch.width; ++column)
				{
					const double weightU = bernstein(degreeU, column, u);
					result += patch.controlPoints[static_cast<std::size_t>(row * patch.width + column)].position * (weightU * weightV);
				}
			}
			return result;
		}

		bool tessellatePatch(const Patch& patch, std::vector<ReferenceTriangle>& triangles, std::size_t& triangleCount)
		{
			if (patch.width < 2 || patch.height < 2 ||
			    patch.controlPoints.size() < static_cast<std::size_t>(patch.width) * static_cast<std::size_t>(patch.height))
			{
				return false;
			}

			const int segmentsU = std::max(2, std::min(32, (patch.width - 1) * 4));
			const int segmentsV = std::max(2, std::min(32, (patch.height - 1) * 4));
			const std::array<float, 3> color = shaderColor(patch.shader);
			const bool utility = isUtilityShader(patch.shader);
			const std::size_t before = triangles.size();

			for (int v = 0; v < segmentsV; ++v)
			{
				for (int u = 0; u < segmentsU; ++u)
				{
					const double u0 = static_cast<double>(u) / segmentsU;
					const double u1 = static_cast<double>(u + 1) / segmentsU;
					const double v0 = static_cast<double>(v) / segmentsV;
					const double v1 = static_cast<double>(v + 1) / segmentsV;

					const Vec3 p00 = evaluatePatch(patch, u0, v0);
					const Vec3 p10 = evaluatePatch(patch, u1, v0);
					const Vec3 p01 = evaluatePatch(patch, u0, v1);
					const Vec3 p11 = evaluatePatch(patch, u1, v1);

					ReferenceTriangle first;
					first.a = p00;
					first.b = p10;
					first.c = p11;
					first.normal = normalize(cross(first.b - first.a, first.c - first.a));
					first.color = color;
					first.shader = patch.shader;
					first.utility = utility;
					triangles.push_back(std::move(first));

					ReferenceTriangle second;
					second.a = p00;
					second.b = p11;
					second.c = p01;
					second.normal = normalize(cross(second.b - second.a, second.c - second.a));
					second.color = color;
					second.shader = patch.shader;
					second.utility = utility;
					triangles.push_back(std::move(second));
				}
			}

			triangleCount = triangles.size() - before;
			return triangleCount > 0;
		}
	}

	bool isUtilityShader(const std::string& shader)
	{
		const std::string name = lower(shader);
		static const std::array<const char*, 13> utilityNames = {{
			"caulk", "clip", "trigger", "hint", "skip", "nodraw", "areaportal", "portal", "origin", "donotenter", "sky", "skies", "fog"
		}};
		for (const char* utilityName : utilityNames)
		{
			if (name.find(utilityName) != std::string::npos)
			{
				return true;
			}
		}
		return false;
	}

	ReferenceMesh buildReferenceMesh(const Map& map)
	{
		ReferenceMesh mesh;
		mesh.minBounds = Vec3{ std::numeric_limits<double>::max(), std::numeric_limits<double>::max(), std::numeric_limits<double>::max() };
		mesh.maxBounds = Vec3{ std::numeric_limits<double>::lowest(), std::numeric_limits<double>::lowest(), std::numeric_limits<double>::lowest() };

		for (const Entity& entity : map.entities)
		{
			for (const Brush& brush : entity.brushes)
			{
				std::size_t count = 0;
				if (tessellateBrush(brush, mesh.triangles, count))
				{
					mesh.brushTriangles += count;
				}
				else
				{
					++mesh.skippedBrushes;
				}
			}

			for (const Patch& patch : entity.patches)
			{
				std::size_t count = 0;
				if (tessellatePatch(patch, mesh.triangles, count))
				{
					mesh.patchTriangles += count;
				}
				else
				{
					++mesh.skippedPatches;
				}
			}
		}

		std::vector<std::pair<double, double>> groundSamples;
		groundSamples.reserve(mesh.triangles.size());
		for (const ReferenceTriangle& triangle : mesh.triangles)
		{
			mesh.minBounds.x = std::min({ mesh.minBounds.x, triangle.a.x, triangle.b.x, triangle.c.x });
			mesh.minBounds.y = std::min({ mesh.minBounds.y, triangle.a.y, triangle.b.y, triangle.c.y });
			mesh.minBounds.z = std::min({ mesh.minBounds.z, triangle.a.z, triangle.b.z, triangle.c.z });
			mesh.maxBounds.x = std::max({ mesh.maxBounds.x, triangle.a.x, triangle.b.x, triangle.c.x });
			mesh.maxBounds.y = std::max({ mesh.maxBounds.y, triangle.a.y, triangle.b.y, triangle.c.y });
			mesh.maxBounds.z = std::max({ mesh.maxBounds.z, triangle.a.z, triangle.b.z, triangle.c.z });

			if (triangle.utility)
			{
				++mesh.utilityTriangles;
				continue;
			}
			if (triangle.normal.z > 0.5)
			{
				const double area = 0.5 * length(cross(triangle.b - triangle.a, triangle.c - triangle.a));
				if (area > 1e-9)
				{
					groundSamples.emplace_back((triangle.a.z + triangle.b.z + triangle.c.z) / 3.0, area);
				}
			}
		}

		if (mesh.triangles.empty())
		{
			mesh.minBounds = Vec3{};
			mesh.maxBounds = Vec3{};
			mesh.floorHeight = 0.0;
			return mesh;
		}

		std::vector<double> entityHeights;
		for (const Entity& entity : map.entities)
		{
			const std::string* origin = entity.find("origin");
			double x = 0.0, y = 0.0, z = 0.0;
			if (origin && std::sscanf(origin->c_str(), "%lf %lf %lf", &x, &y, &z) == 3)
			{
				entityHeights.push_back(z);
			}
		}

		bool usePlayableRange = !entityHeights.empty();
		if (usePlayableRange)
		{
			std::sort(entityHeights.begin(), entityHeights.end());
			const double medianEntityHeight = entityHeights[entityHeights.size() / 2];
			std::vector<std::pair<double, double>> filtered;
			for (const auto& sample : groundSamples)
			{
				if (sample.first >= medianEntityHeight - 500.0 && sample.first <= medianEntityHeight + 500.0)
				{
					filtered.push_back(sample);
				}
			}
			if (filtered.empty())
			{
				usePlayableRange = false;
			}
			else
			{
				groundSamples = std::move(filtered);
			}
		}

		std::sort(groundSamples.begin(), groundSamples.end(), [](const auto& a, const auto& b) {
			return a.first < b.first;
		});
		double totalArea = 0.0;
		for (const auto& sample : groundSamples)
		{
			totalArea += sample.second;
		}
		if (totalArea > 1e-9)
		{
			double accumulated = 0.0;
			for (const auto& sample : groundSamples)
			{
				accumulated += sample.second;
				if (accumulated >= totalArea * (usePlayableRange ? 0.25 : 0.05))
				{
					mesh.floorHeight = sample.first;
					break;
				}
			}
		}
		else
		{
			mesh.floorHeight = mesh.minBounds.z;
		}

		mesh.groundMinBounds = mesh.minBounds;
		mesh.groundMaxBounds = mesh.maxBounds;
		Vec3 groundMin{ std::numeric_limits<double>::max(), std::numeric_limits<double>::max(), std::numeric_limits<double>::max() };
		Vec3 groundMax{ std::numeric_limits<double>::lowest(), std::numeric_limits<double>::lowest(), std::numeric_limits<double>::lowest() };
		bool foundGround = false;
		for (const ReferenceTriangle& triangle : mesh.triangles)
		{
			if (triangle.utility || triangle.normal.z <= 0.5)
			{
				continue;
			}
			const double z = (triangle.a.z + triangle.b.z + triangle.c.z) / 3.0;
			if (z < mesh.floorHeight - 64.0 || z > mesh.floorHeight + 64.0)
			{
				continue;
			}
			foundGround = true;
			groundMin.x = std::min({ groundMin.x, triangle.a.x, triangle.b.x, triangle.c.x });
			groundMin.y = std::min({ groundMin.y, triangle.a.y, triangle.b.y, triangle.c.y });
			groundMin.z = std::min({ groundMin.z, triangle.a.z, triangle.b.z, triangle.c.z });
			groundMax.x = std::max({ groundMax.x, triangle.a.x, triangle.b.x, triangle.c.x });
			groundMax.y = std::max({ groundMax.y, triangle.a.y, triangle.b.y, triangle.c.y });
			groundMax.z = std::max({ groundMax.z, triangle.a.z, triangle.b.z, triangle.c.z });
		}
		if (foundGround)
		{
			mesh.groundMinBounds = groundMin;
			mesh.groundMaxBounds = groundMax;
			mesh.hasGroundBounds = true;
		}

		return mesh;
	}
}
