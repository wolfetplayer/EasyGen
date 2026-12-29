#include "easygen/core/map.hpp"

namespace easygen
{
	const std::string *Entity::find(std::string_view key) const
	{
		for (const auto& property : properties)
		{
			if (property.key == key)
			{
				return &property.value;
			}
		}
		return nullptr;
	}

	std::string Entity::classname() const
	{
		const std::string *value = find("classname");
		return value ? *value : std::string();
	}
}
