/*
This Source Code Form is subject to the
terms of the Mozilla Public License, v.
2.0. If a copy of the MPL was not
distributed with this file, You can
obtain one at
http://mozilla.org/MPL/2.0/.
*/

#pragma once

#include <vector>

// the cloud of snow a vehicle throws up as it goes through the loose snow lying on the track (gfx.snow.wake): the particles of the
// sources particle_manager::insert_snow_wake() puts under its wheel sets, the more and the faster the faster it goes
namespace snow_wake {

// what the vehicle meets: its speed, m/s, the snow lying on the track before it, m (TTrack::snow_at()), how much of the snow
// lying the wind can still carry, 0..1 (snow_cover::fresh()), and how wet it is, 0..1 (snow_cover::wetness())
struct conditions {
	double speed{0.0};
	double snow{0.0};
	float loose{0.f};
	float wetness{0.f};
};

// how much snow is thrown up, 0..1: none at a walking pace, on a track with a few centimetres or none, or in wet snow which
// packs instead of flying; full in deep dry powder once the vehicle goes faster than a run
float strength(conditions const &Conditions);
// the snow a vehicle throws up, m: Ahead what lies on the track before it, Beside the depth lying around (snow_cover::depth()). a vehicle
// behind another one goes over the track it cleared, yet the air the train drags along still lifts the loose snow beside the track
// and what the ones before it threw up: half of what lies there
double lifted(double const Ahead, double const Beside);
// what share of the velocity of the vehicle the particles born now get: the air it drags along carries the cloud after it.
// none up to 20 km/h, a tenth at 40 km/h, most of 0.45 from 90 km/h: the rest leaves the cloud trailing behind the source
float carried_share(double const Speed);
// what the spawn rate of a source is multiplied by: grows with the speed, three times the rate at 30 m/s
float rate_scale(double const Speed);
// what the launch velocity of the particles is multiplied by: the faster the vehicle, the further the snow flies
float velocity_scale(double const Speed);

// what the vehicle runs on (its .fiz): how many axles it has, the distance between its bogie pivots and between the axles of a
// bogie, m (TMoverParameters::NAxles, BDist, ADist), and its length, m
struct running_gear {
	int axles{0};
	double bogies{0.0};
	double axle_spacing{0.0};
	double length{0.0};
};
// most wheel sets of a vehicle given a source of their own
int constexpr MAX_AXLES{12};
// where the wheel sets of the vehicle are, m from its centre along it: each throws up the snow under it. a vehicle on bogies
// (four axles or more and the pivots further apart than the axles) has half of them in each bogie, spread over the axle spacing
// around its pivot; one without has them spread evenly over the longer of the two distances. with neither known, two near its
// ends, 1.5 m in from the buffers, as the cloud was thrown before the wheel sets were known
std::vector<double> axle_offsets(running_gear const &Gear);

} // namespace snow_wake
