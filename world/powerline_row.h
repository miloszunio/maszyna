/*
This Source Code Form is subject to the
terms of the Mozilla Public License, v.
2.0. If a copy of the MPL was not
distributed with this file, You can
obtain one at
http://mozilla.org/MPL/2.0/.
*/

#pragma once

// Power lines: a row of poles put down along a line, such as the lamps beside a road or a fence: each as far from the one
// before it, all as far from the line, their arms reaching out over it. The line is one of the scenery (metres, y up), seen
// from above. Code independent of the rest of the simulator (the standard library and glm).

#include <array>
#include <limits>
#include <vector>

#include <glm/glm.hpp>

namespace powerline
{

struct RowSettings
{
	double spacing{25.0}; // m between the poles, along the row
	double offset{0.7}; // m from the line out to the poles
	double start{0.0}; // m along the row from its start to the first pole
	bool left{false}; // the poles stand on the left of the line, looking along it; otherwise on its right
};

struct RowPlace
{
	glm::dvec3 foot{0.0}; // as high as the line is there
	double yaw{0.0}; // degrees, as a pole is turned: its +z, where an arm of the heading 0 reaches out, faces the line
};

// the most poles a row has: a spacing typed too small doesn't fill the scenery
std::size_t constexpr MostRowPoles{500};

// the places of the poles of the row along the Line, from its first point on; empty when it's shorter than the start or a
// setting isn't a number the row can be laid with. MostRowPoles + 1 of them when there would be more than MostRowPoles
std::vector<RowPlace> RowAlong(std::vector<glm::dvec3> const &Line, RowSettings const &Settings);

// what a road has beside its roadway on one side: a kerb, a shoulder, a pavement
struct RoadSide
{
	double width{0.0}; // m, all of it
	bool kerbed{false}; // it starts with a kerb: one of its own or that of a pavement
};

// a point of a road followed one way: its axis, the way to its left and what's on each of its sides (left, right)
struct RoadPoint
{
	glm::dvec3 axis{0.0};
	glm::dvec3 left{0.0}; // level, unit
	std::array<double, 2> edge{}; // m from the axis to the outer edge
	std::array<RoadSide, 2> beside{};
};

// the point of a road on its Axis, going the Way of its axis (of any length), its roadway HalfWidth wide each way and the Sides
// (left, right along the axis) beside it. Followed against the axis (Reversed), the sides change places
RoadPoint RoadPointOf(glm::dvec3 const &Axis, glm::dvec3 const &Way, double HalfWidth, std::array<RoadSide, 2> const &Sides, bool Reversed);

// where a point of the scenery is by a road
struct RoadSpot
{
	double along{0.0}; // m along the axis from the first of its points
	double aside{0.0}; // m from the axis to the left, below 0 to the right
	double past{std::numeric_limits<double>::max()}; // m past the outer edge, below 0 on the road
};
RoadSpot SpotBy(std::vector<RoadPoint> const &Road, glm::dvec3 const &Point);

// the outer edge of a road between two places along it (RoadSpot::along), from From to To, on the Left of the road or its right
struct RoadEdge
{
	std::vector<glm::dvec3> line;
	RoadSide beside; // the least there is between it and the roadway; kerbed when it's all the way
};
RoadEdge EdgeBetween(std::vector<RoadPoint> const &Road, double From, double To, bool Left);

} // namespace powerline
