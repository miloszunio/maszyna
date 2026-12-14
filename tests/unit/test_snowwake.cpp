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
	CHECK(snow_wake::carried_share(30.0) == doctest::Approx(0.7f));
}

TEST_CASE("snow wake: a vehicle on a cleared track still lifts the snow beside it") {
	// the first one meets the snow on the track
	CHECK(snow_wake::lifted(0.22, 0.22) == doctest::Approx(0.22));
	// the ones behind it half of what lies beside the track
	CHECK(snow_wake::lifted(0.0, 0.22) == doctest::Approx(0.11));
	CHECK(snow_wake::strength({30.0, snow_wake::lifted(0.0, 0.22), 1.f, 0.f}) > 0.5f);
	CHECK(snow_wake::lifted(0.0, 0.0) == 0.0);
}
