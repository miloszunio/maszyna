/*
This Source Code Form is subject to the
terms of the Mozilla Public License, v.
2.0. If a copy of the MPL was not
distributed with this file, You can
obtain one at
http://mozilla.org/MPL/2.0/.
*/

#include "stdafx.h"
#include "vehicle/snowwake.h"

#include <algorithm>
#include <cmath>

namespace {

float smoothstep(float const Edge0, float const Edge1, float const Value)
{
	auto const t{std::clamp((Value - Edge0) / (Edge1 - Edge0), 0.f, 1.f)};
	return t * t * (3.f - 2.f * t);
}

// Count wheel sets spread evenly over Span around Centre, m
void spread_axles(std::vector<double> &Offsets, int const Count, double const Span, double const Centre)
{
	if (Count == 1)
	{
		Offsets.emplace_back(Centre);
		return;
	}
	for (int axle = 0; axle < Count; ++axle)
	{
		Offsets.emplace_back(Centre + Span * (static_cast<double>(axle) / static_cast<double>(Count - 1) - 0.5));
	}
}

} // namespace

std::vector<double> snow_wake::axle_offsets(running_gear const &Gear)
{
	std::vector<double> offsets;
	auto const half{std::max(0.5 * Gear.length - 0.5, 0.0)};
	auto const axles{std::min(Gear.axles, MAX_AXLES)};
	auto const longest{std::max(Gear.bogies, Gear.axle_spacing)};
	if ((axles <= 0) || (longest <= 0.0))
	{
		auto const end{std::max(0.5 * Gear.length - 1.5, 0.0)};
		offsets.emplace_back(end);
		offsets.emplace_back(-end);
		return offsets;
	}
	if ((axles >= 4) && (Gear.bogies > Gear.axle_spacing))
	{
		auto const front{axles - axles / 2};
		spread_axles(offsets, front, Gear.axle_spacing, 0.5 * Gear.bogies);
		spread_axles(offsets, axles - front, Gear.axle_spacing, -0.5 * Gear.bogies);
	}
	else
	{
		spread_axles(offsets, axles, longest, 0.0);
	}
	// no wheel set out past the buffers, however the .fiz has it
	for (auto &offset : offsets)
	{
		offset = std::clamp(offset, -half, half);
	}
	return offsets;
}

float snow_wake::strength(conditions const &Conditions)
{
	auto const speed{static_cast<float>(std::abs(Conditions.speed))};
	auto const snow{static_cast<float>(Conditions.snow)};
	// a few centimetres of snow make a little dust, a deep layer the full cloud
	auto const depth{smoothstep(0.01f, 0.10f, snow)};
	// the powder flies, the packed snow less, the wet snow hardly at all
	auto const powder{(0.35f + 0.65f * std::clamp(Conditions.loose, 0.f, 1.f)) * (1.f - 0.85f * std::clamp(Conditions.wetness, 0.f, 1.f))};
	// hardly any up to 10 km/h, building up from 25 km/h, full from 35 km/h
	return depth * powder * smoothstep(2.5f, 10.f, speed);
}

double snow_wake::lifted(double const Ahead, double const Beside)
{
	constexpr double beside_share{0.5};
	return std::max(std::max(Ahead, 0.0), beside_share * std::max(Beside, 0.0));
}

float snow_wake::carried_share(double const Speed)
{
	return 0.6f * smoothstep(3.5f, 22.f, static_cast<float>(std::abs(Speed)));
}

float snow_wake::rate_scale(double const Speed)
{
	return std::clamp(static_cast<float>(std::abs(Speed)) / 8.f, 0.5f, 4.f);
}

float snow_wake::velocity_scale(double const Speed)
{
	return 0.6f + 0.1f * std::min(static_cast<float>(std::abs(Speed)), 40.f);
}
