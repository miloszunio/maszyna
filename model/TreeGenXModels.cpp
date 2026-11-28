/*
This Source Code Form is subject to the
terms of the Mozilla Public License, v.
2.0. If a copy of the MPL was not
distributed with this file, You can
obtain one at
http://mozilla.org/MPL/2.0/.
*/

#include "stdafx.h"
#include "model/TreeGenXModels.h"

#include "simulation/simulationtime.h"
#include "utilities/Globals.h"
#include "utilities/Logs.h"
#include "utilities/utilities.h"
#include "world/trees/treepool.h"

#include <chrono>
#include <filesystem>
#include <format>

namespace treegenx
{

namespace
{

// the profiles of species which the game takes before the ones it knows: a file a species, named by its id
constexpr char const *profiles_folder{"data/treegenx/"};

bool on_disk(std::string const &Name)
{
	return false == FileCased(Name + ".e3d").empty() || false == FileCased(Name + ".t3d").empty();
}

} // namespace

float share()
{
	return std::clamp(Global.treegenx_share, 0.05f, 1.f);
}

std::string resolve(std::string const &Name)
{
	// a variant is named straight in the folder of the pool; the models made sit a folder deeper
	std::string_view name{Name};
	if (name.starts_with(paths::models))
		name.remove_prefix(std::string_view{paths::models}.size());
	if (false == name.starts_with(trees::pool_folder))
		return Name;
	auto const rest{name.substr(trees::pool_folder.size())};
	if (rest.find('/') != std::string_view::npos)
		return Name;
	auto const variant{trees::parse_variant(rest)};
	if (false == variant.has_value())
		return Name;
	auto const time{trees::season_of(simulation::Time.year_day())};
	auto const made{trees::made_folder(time, share()) + variant->name()};
	auto const path{std::string{paths::models} + made};
	if (on_disk(path))
	{
		// the text model made once the game has its binary copy: the copy is read, the text only takes the room
		if (auto const text{FileCased(path + ".t3d")}; false == text.empty() && false == FileCased(path + ".e3d").empty())
		{
			std::error_code error;
			std::filesystem::remove(text, error);
		}
		return made;
	}
	auto const start{std::chrono::steady_clock::now()};
	std::string error;
	if (false == trees::write_variant(*variant, time, share(), profiles_folder, path + ".t3d", error))
	{
		ErrorLog(std::format("TreeGenX: the model of {} can't be made: {}", variant->name(), error), logtype::model);
		return Name;
	}
	auto const took{std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count()};
	WriteLog(std::format("TreeGenX: made the model of {} for the {} in {:.2f} s", variant->name(), trees::season_name(time), took), logtype::model);
	return made;
}

} // namespace treegenx
