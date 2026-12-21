#include "stdafx.h"
#include "doctest.h"

#include "world/powerline_row.h"

#include <array>
#include <cmath>
#include <limits>
#include <numbers>
#include <vector>

// a row of poles along a line (world/powerline_row.h): evenly apart, as far from the line, turned to it

namespace
{

double flatDistance(glm::dvec3 const &A, glm::dvec3 const &B)
{
	return std::hypot(A.x - B.x, A.z - B.z);
}

// where the +z of a pole turned by the yaw faces
glm::dvec3 facing(double const Yaw)
{
	auto const angle{Yaw * std::numbers::pi / 180.0};
	return {std::sin(angle), 0.0, std::cos(angle)};
}

} // namespace

TEST_CASE("power line row: along a straight, evenly apart on the side asked for, facing the line")
{
	std::vector const line{glm::dvec3{0.0, 10.0, 0.0}, glm::dvec3{100.0, 12.0, 0.0}};
	// along +x the right is +z
	auto const right{powerline::RowAlong(line, {.spacing = 25.0, .offset = 0.7})};
	REQUIRE(right.size() == 5);
	for (std::size_t i = 0; i < right.size(); ++i)
	{
		CHECK(right[i].foot.x == doctest::Approx(25.0 * static_cast<double>(i)));
		CHECK(right[i].foot.z == doctest::Approx(0.7));
		CHECK(right[i].foot.y == doctest::Approx(10.0 + 0.5 * static_cast<double>(i)));
		CHECK(facing(right[i].yaw).z == doctest::Approx(-1.0));
	}
	auto const left{powerline::RowAlong(line, {.spacing = 40.0, .offset = 2.0, .start = 10.0, .left = true})};
	REQUIRE(left.size() == 3);
	CHECK(left[0].foot.x == doctest::Approx(10.0));
	CHECK(left[2].foot.x == doctest::Approx(90.0));
	CHECK(left[0].foot.z == doctest::Approx(-2.0));
	CHECK(facing(left[0].yaw).z == doctest::Approx(1.0));
}

TEST_CASE("power line row: round a bend the poles are as far from the line, none left out nor doubled")
{
	// a quarter of a circle of 50 m, in 2 degree chords, from +x round to +z: its middle on the right
	std::vector<glm::dvec3> line;
	for (int degrees = 0; degrees <= 90; degrees += 2)
	{
		auto const angle{degrees * std::numbers::pi / 180.0};
		line.emplace_back(50.0 * std::sin(angle), 0.0, 50.0 - 50.0 * std::cos(angle));
	}
	glm::dvec3 const middle{0.0, 0.0, 50.0};
	for (bool const left : {false, true})
	{
		INFO(left);
		auto const places{powerline::RowAlong(line, {.spacing = 10.0, .offset = 3.0, .left = left})};
		auto const radius{left ? 53.0 : 47.0};
		CHECK(places.size() == static_cast<std::size_t>(radius * std::numbers::pi / 2.0 / 10.0) + 1);
		for (std::size_t i = 0; i < places.size(); ++i)
		{
			CHECK(flatDistance(places[i].foot, middle) == doctest::Approx(radius).epsilon(0.001));
			if (i > 0)
				CHECK(flatDistance(places[i].foot, places[i - 1].foot) == doctest::Approx(10.0).epsilon(0.01));
			// turned to the line: away from the middle on its inside, towards it on its outside
			auto const inward{glm::normalize(middle - places[i].foot)};
			CHECK(glm::dot(facing(places[i].yaw), inward) * (left ? 1.0 : -1.0) > 0.99);
		}
	}
	// a corner of 90 degrees: the row turns where its two stretches meet
	auto const corner{powerline::RowAlong({{0.0, 0.0, 0.0}, {20.0, 0.0, 0.0}, {20.0, 0.0, 20.0}}, {.spacing = 21.0, .offset = 1.0, .left = true})};
	REQUIRE(corner.size() == 3);
	CHECK(corner[1].foot.x == doctest::Approx(21.0));
	CHECK(corner[1].foot.z == doctest::Approx(-1.0));
	CHECK(corner[2].foot.z == doctest::Approx(20.0));
}

TEST_CASE("power line row: a bend tighter than the offset doesn't send the row back")
{
	std::vector<glm::dvec3> line{{-20.0, 0.0, 0.0}};
	for (int degrees = 0; degrees <= 180; degrees += 10)
	{
		auto const angle{degrees * std::numbers::pi / 180.0};
		line.emplace_back(2.0 * std::sin(angle), 0.0, 2.0 - 2.0 * std::cos(angle));
	}
	line.emplace_back(-20.0, 0.0, 4.0);
	for (auto const &place : powerline::RowAlong(line, {.spacing = 5.0, .offset = 1.0}))
	{
		CHECK(std::isfinite(place.foot.x));
		CHECK(place.foot.x < 2.0);
		CHECK(place.foot.z > 0.9);
		CHECK(place.foot.z < 3.1);
	}
}

TEST_CASE("power line row: nothing to lay a row with, no row")
{
	std::vector const line{glm::dvec3{0.0}, glm::dvec3{10.0, 0.0, 0.0}};
	CHECK(powerline::RowAlong({}, {}).empty());
	CHECK(powerline::RowAlong({glm::dvec3{1.0}, glm::dvec3{1.0}}, {}).empty());
	CHECK(powerline::RowAlong(line, {.spacing = 0.0}).empty());
	CHECK(powerline::RowAlong(line, {.spacing = std::numeric_limits<double>::quiet_NaN()}).empty());
	CHECK(powerline::RowAlong(line, {.offset = -1.0}).empty());
	CHECK(powerline::RowAlong(line, {.start = 11.0}).empty());
	// shorter than the spacing: the one at its start
	CHECK(powerline::RowAlong(line, {.spacing = 25.0}).size() == 1);
	CHECK(powerline::RowAlong({glm::dvec3{0.0}, glm::dvec3{1.0e6, 0.0, 0.0}}, {.spacing = 1.0}).size() == powerline::MostRowPoles + 1);
}

TEST_CASE("power line row: a road followed against its axis has its sides the other way round")
{
	std::array<powerline::RoadSide, 2> const sides{{{2.0, true}, {1.0, false}}}; // a pavement on its left, a shoulder on its right
	auto const along{powerline::RoadPointOf({0.0, 5.0, 0.0}, {0.0, 0.3, 8.0}, 3.5, sides, false)};
	// going +z the left is +x
	CHECK(along.left.x == doctest::Approx(1.0));
	CHECK(along.left.y == doctest::Approx(0.0));
	CHECK(along.edge[0] == doctest::Approx(5.5));
	CHECK(along.edge[1] == doctest::Approx(4.5));
	auto const back{powerline::RoadPointOf({0.0, 5.0, 0.0}, {0.0, 0.3, 8.0}, 3.5, sides, true)};
	CHECK(back.left.x == doctest::Approx(-1.0));
	CHECK(back.edge[0] == doctest::Approx(4.5));
	CHECK(back.beside[1].kerbed);
}

TEST_CASE("power line row: between two clicks along a street the lamps stand behind its pavement, whichever way it's clicked")
{
	// two pieces of a street along +z, the second laid the other way: 0 to 60 m, then 120 back to 60 m
	std::array<powerline::RoadSide, 2> const first{{{2.0, true}, {1.0, false}}};
	std::array<powerline::RoadSide, 2> const second{{{1.0, false}, {2.0, true}}};
	std::vector<powerline::RoadPoint> road;
	for (double const z : {0.0, 30.0, 60.0})
		road.push_back(powerline::RoadPointOf({0.0, 0.0, z}, {0.0, 0.0, 1.0}, 3.0, first, false));
	for (double const z : {60.0, 90.0, 120.0})
		road.push_back(powerline::RoadPointOf({0.0, 0.0, z}, {0.0, 0.0, -1.0}, 3.0, second, true));
	auto const start{powerline::SpotBy(road, {4.0, 0.0, 10.0})};
	CHECK(start.along == doctest::Approx(10.0));
	CHECK(start.aside == doctest::Approx(4.0));
	CHECK(start.past == doctest::Approx(-1.0)); // on the pavement
	auto const finish{powerline::SpotBy(road, {4.5, 0.0, 110.0})};
	CHECK(finish.along == doctest::Approx(110.0));
	CHECK(powerline::SpotBy(road, {-9.0, 0.0, 50.0}).past == doctest::Approx(5.0));

	auto const there{powerline::EdgeBetween(road, start.along, finish.along, true)};
	CHECK(there.beside.width == doctest::Approx(2.0));
	CHECK(there.beside.kerbed);
	CHECK(there.line.front().z == doctest::Approx(10.0));
	CHECK(there.line.back().z == doctest::Approx(110.0));
	auto const lamps{powerline::RowAlong(there.line, {.spacing = 25.0, .offset = 0.7, .left = true})};
	REQUIRE(lamps.size() == 5);
	// clicked from its far end: the same side, the first lamp at the first click
	auto const back{powerline::EdgeBetween(road, finish.along, start.along, true)};
	CHECK(back.line.front().z == doctest::Approx(110.0));
	auto const lampsBack{powerline::RowAlong(back.line, {.spacing = 25.0, .offset = 0.7, .left = false})};
	REQUIRE(lampsBack.size() == 5);
	for (std::size_t i = 0; i < lamps.size(); ++i)
	{
		CHECK(lamps[i].foot.x == doctest::Approx(5.7));
		CHECK(lampsBack[i].foot.x == doctest::Approx(5.7));
		CHECK(lampsBack[4 - i].foot.z == doctest::Approx(lamps[i].foot.z));
		// the arms reach out over the street
		CHECK(facing(lamps[i].yaw).x == doctest::Approx(-1.0));
		CHECK(facing(lampsBack[i].yaw).x == doctest::Approx(-1.0));
	}
	// the other side has a shoulder and no kerb
	CHECK_FALSE(powerline::EdgeBetween(road, 0.0, 120.0, false).beside.kerbed);
	CHECK(powerline::EdgeBetween({}, 0.0, 1.0, true).line.empty());
}
