/*
This Source Code Form is subject to the
terms of the Mozilla Public License, v.
2.0. If a copy of the MPL was not
distributed with this file, You can
obtain one at
http://mozilla.org/MPL/2.0/.
*/

#include "stdafx.h"
#include "doctest.h"
#include "vehicle/snowwake.h"

#include <cmath>

TEST_CASE("snow wake: none standing, none without snow, none in wet snow")
{
	CHECK(snow_wake::strength({0.0, 0.4, 1.f, 0.f}) == 0.f);
	CHECK(snow_wake::strength({30.0, 0.0, 1.f, 0.f}) == 0.f);
	CHECK(snow_wake::strength({30.0, 0.4, 1.f, 1.f}) < 0.2f);
}

TEST_CASE("snow wake: full in deep dry powder at speed, more the faster")
{
	CHECK(snow_wake::strength({30.0, 0.4, 1.f, 0.f}) == doctest::Approx(1.f));
	CHECK(snow_wake::strength({30.0, 0.4, 0.f, 0.f}) < snow_wake::strength({30.0, 0.4, 1.f, 0.f}));
	CHECK(snow_wake::strength({-30.0, 0.4, 1.f, 0.f}) == snow_wake::strength({30.0, 0.4, 1.f, 0.f}));
	CHECK(snow_wake::rate_scale(30.0) > snow_wake::rate_scale(5.0));
	CHECK(snow_wake::velocity_scale(30.0) > snow_wake::velocity_scale(5.0));
	CHECK(snow_wake::carried_share(5.0) == 0.f);
	CHECK(snow_wake::carried_share(11.0) > 0.f);
	CHECK(snow_wake::carried_share(30.0) == doctest::Approx(0.45f));
}

TEST_CASE("snow wake: a source under each wheel set")
{
	// Bo'Bo' locomotive: pivots 10 m apart, 2.7 m between the axles of a bogie
	auto const bobo{snow_wake::axle_offsets({4, 10.0, 2.7, 16.0})};
	REQUIRE(bobo.size() == 4);
	CHECK(bobo[0] == doctest::Approx(3.65));
	CHECK(bobo[1] == doctest::Approx(6.35));
	CHECK(bobo[2] == doctest::Approx(-6.35));
	CHECK(bobo[3] == doctest::Approx(-3.65));
	// Co'Co': three axles in each bogie, the middle one under the pivot
	auto const coco{snow_wake::axle_offsets({6, 11.0, 4.0, 19.0})};
	REQUIRE(coco.size() == 6);
	CHECK(coco[1] == doctest::Approx(5.5));
	CHECK(coco[4] == doctest::Approx(-5.5));
	// a two-axle wagon: the axles at the ends of the wheelbase
	auto const twoaxle{snow_wake::axle_offsets({2, 0.0, 9.0, 14.0})};
	REQUIRE(twoaxle.size() == 2);
	CHECK(twoaxle[0] == doctest::Approx(-4.5));
	CHECK(twoaxle[1] == doctest::Approx(4.5));
}

TEST_CASE("snow wake: without the axles known, the two sources near the ends as before")
{
	auto const unknown{snow_wake::axle_offsets({0, 0.0, 0.0, 20.0})};
	REQUIRE(unknown.size() == 2);
	CHECK(unknown[0] == doctest::Approx(8.5));
	CHECK(unknown[1] == doctest::Approx(-8.5));
	// no more than the cap, and none past the buffers
	auto const many{snow_wake::axle_offsets({40, 30.0, 8.0, 10.0})};
	CHECK(many.size() == static_cast<std::size_t>(snow_wake::MAX_AXLES));
	for (auto const offset : many)
	{
		CHECK(std::abs(offset) <= 4.5);
	}
}

TEST_CASE("snow wake: a vehicle on a cleared track still lifts the snow beside it")
{
	// the first one meets the snow on the track
	CHECK(snow_wake::lifted(0.22, 0.22) == doctest::Approx(0.22));
	// the ones behind it half of what lies beside the track
	CHECK(snow_wake::lifted(0.0, 0.22) == doctest::Approx(0.11));
	CHECK(snow_wake::strength({30.0, snow_wake::lifted(0.0, 0.22), 1.f, 0.f}) > 0.5f);
	CHECK(snow_wake::lifted(0.0, 0.0) == 0.0);
}
