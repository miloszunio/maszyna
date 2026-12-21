/*
This Source Code Form is subject to the
terms of the Mozilla Public License, v.
2.0. If a copy of the MPL was not
distributed with this file, You can
obtain one at
http://mozilla.org/MPL/2.0/.
*/

#include "stdafx.h"
#include "world/powerline_row.h"

#include <algorithm>
#include <cmath>
#include <numbers>
#include <span>

namespace powerline
{

namespace
{

// the shortest stretch of the line taken for one: its points closer than that are one point (metres)
double constexpr shortestStretch{0.01};
// the same for the points a road is followed by (metres)
double constexpr shortestRoad{1e-6};
// the least spacing of the poles (metres)
double constexpr leastSpacing{0.5};
// a pole this near past the end of the row still belongs to it: the lengths are sums (metres)
double constexpr endSlack{0.001};
// how much further than the offset the corner of the row is on a sharp bend of the line, at most (times the offset)
double constexpr sharpestCorner{2.0};

double flatLength(glm::dvec3 const &Vector)
{
	return std::hypot(Vector.x, Vector.z);
}

glm::dvec3 flatWay(glm::dvec3 const &From, glm::dvec3 const &To)
{
	glm::dvec3 const way{To.x - From.x, 0.0, To.z - From.z};
	return way / flatLength(way);
}

// out of the line, square to the way it goes: to its left or to its right
glm::dvec3 outOf(glm::dvec3 const &Way, bool const Left)
{
	return Left ? glm::dvec3{Way.z, 0.0, -Way.x} : glm::dvec3{-Way.z, 0.0, Way.x};
}

std::vector<glm::dvec3> distinctPoints(std::vector<glm::dvec3> const &Line)
{
	std::vector<glm::dvec3> points;
	for (auto const &point : Line)
	{
		if (points.empty() || flatLength(point - points.back()) >= shortestStretch)
		{
			points.push_back(point);
		}
	}
	return points;
}

// the line the poles stand on: beside the Points by the offset, its corners where the two stretches beside them meet
std::vector<glm::dvec3> besideLine(std::span<glm::dvec3 const> const Points, RowSettings const &Settings)
{
	std::vector<glm::dvec3> row;
	for (std::size_t i = 0; i < Points.size(); ++i)
	{
		auto const before{flatWay(Points[i > 0 ? i - 1 : 0], Points[i > 0 ? i : 1])};
		auto const after{i + 1 < Points.size() ? flatWay(Points[i], Points[i + 1]) : before};
		auto const out{outOf(before, Settings.left) + outOf(after, Settings.left)};
		// the line turning back on itself has no way out between its two ways
		auto const between{glm::length(out) > 1e-6 ? glm::normalize(out) : outOf(before, Settings.left)};
		auto const lean{std::max(glm::dot(between, outOf(before, Settings.left)), 1.0 / sharpestCorner)};
		auto const point{Points[i] + between * (Settings.offset / lean)};
		// on the inside of a bend tighter than the offset the row would run back: that point is passed over
		if (row.empty() || glm::dot(glm::dvec3{point.x - row.back().x, 0.0, point.z - row.back().z}, before) > shortestStretch)
		{
			row.push_back(point);
		}
	}
	return row;
}

bool usable(RowSettings const &Settings)
{
	return std::isfinite(Settings.spacing) && Settings.spacing >= leastSpacing && std::isfinite(Settings.offset) && Settings.offset >= 0.0 && std::isfinite(Settings.start) && Settings.start >= 0.0;
}

} // namespace

std::vector<RowPlace> RowAlong(std::vector<glm::dvec3> const &Line, RowSettings const &Settings)
{
	auto const points{distinctPoints(Line)};
	if (points.size() < 2 || false == usable(Settings))
	{
		return {};
	}
	auto const row{besideLine(points, Settings)};
	std::vector<RowPlace> places;
	double passed{0.0}; // m of the row before the stretch
	for (std::size_t i = 1; i < row.size(); ++i)
	{
		auto const length{flatLength(row[i] - row[i - 1])};
		auto const in{-outOf(flatWay(row[i - 1], row[i]), Settings.left)};
		auto const yaw{std::atan2(in.x, in.z) * 180.0 / std::numbers::pi};
		auto next{Settings.start + Settings.spacing * static_cast<double>(places.size())};
		while (next <= passed + length + (i + 1 == row.size() ? endSlack : 0.0))
		{
			places.push_back({glm::mix(row[i - 1], row[i], std::clamp((next - passed) / length, 0.0, 1.0)), yaw});
			if (places.size() > MostRowPoles)
			{
				return places;
			}
			next = Settings.start + Settings.spacing * static_cast<double>(places.size());
		}
		passed += length;
	}
	return places;
}

RoadPoint RoadPointOf(glm::dvec3 const &Axis, glm::dvec3 const &Way, double const HalfWidth, std::array<RoadSide, 2> const &Sides, bool const Reversed)
{
	RoadPoint point{.axis = Axis};
	auto const length{flatLength(Way)};
	auto const way{length > 0.0 ? glm::dvec3{Way.x, 0.0, Way.z} * ((Reversed ? -1.0 : 1.0) / length) : glm::dvec3{0.0, 0.0, 1.0}};
	point.left = outOf(way, true);
	for (std::size_t side = 0; side < 2; ++side)
	{
		point.beside[side] = Sides[Reversed ? 1 - side : side];
		point.edge[side] = HalfWidth + point.beside[side].width;
	}
	return point;
}

RoadSpot SpotBy(std::vector<RoadPoint> const &Road, glm::dvec3 const &Point)
{
	RoadSpot best;
	double passed{0.0};
	auto nearest{std::numeric_limits<double>::max()};
	for (std::size_t i = 1; i < Road.size(); ++i)
	{
		auto const &from{Road[i - 1].axis};
		glm::dvec3 const way{Road[i].axis.x - from.x, 0.0, Road[i].axis.z - from.z};
		auto const length{glm::length(way)};
		if (length < shortestRoad)
		{
			continue;
		}
		glm::dvec3 const to{Point.x - from.x, 0.0, Point.z - from.z};
		auto const share{std::clamp(glm::dot(to, way) / (length * length), 0.0, 1.0)};
		auto const off{to - way * share};
		if (auto const distance{glm::length(off)}; distance < nearest)
		{
			nearest = distance;
			auto const onLeft{glm::dot(off, Road[i].left) >= 0.0};
			auto const side{static_cast<std::size_t>(onLeft ? 0 : 1)};
			best = {passed + share * length, onLeft ? distance : -distance, distance - std::lerp(Road[i - 1].edge[side], Road[i].edge[side], share)};
		}
		passed += length;
	}
	return best;
}

RoadEdge EdgeBetween(std::vector<RoadPoint> const &Road, double const From, double const To, bool const Left)
{
	RoadEdge edge{.beside = {std::numeric_limits<double>::max(), true}};
	auto const side{static_cast<std::size_t>(Left ? 0 : 1)};
	auto const low{std::min(From, To)};
	auto const high{std::max(From, To)};
	auto const add = [&edge, side, Left](RoadPoint const &Before, RoadPoint const &After, double const Share) {
		auto const reach{std::lerp(Before.edge[side], After.edge[side], Share)};
		edge.line.push_back(glm::mix(Before.axis, After.axis, Share) + glm::mix(Before.left, After.left, Share) * (Left ? reach : -reach));
	};
	double passed{0.0};
	for (std::size_t i = 1; i < Road.size(); ++i)
	{
		auto const &before{Road[i - 1]};
		auto const &after{Road[i]};
		auto const length{flatLength(after.axis - before.axis)};
		if (length >= shortestRoad && passed + length >= low && passed <= high)
		{
			add(before, after, std::clamp((low - passed) / length, 0.0, 1.0));
			add(before, after, std::clamp((high - passed) / length, 0.0, 1.0));
			edge.beside.width = std::min({edge.beside.width, before.beside[side].width, after.beside[side].width});
			edge.beside.kerbed = edge.beside.kerbed && before.beside[side].kerbed && after.beside[side].kerbed;
		}
		passed += length;
	}
	if (edge.line.empty())
	{
		return {};
	}
	if (From > To)
	{
		std::ranges::reverse(edge.line);
	}
	return edge;
}

} // namespace powerline
