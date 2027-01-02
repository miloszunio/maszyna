#include "stdafx.h"
#include "doctest.h"

#include "fake_cab.h"

#include <string>
#include <string_view>

// how long a train waits at a stop for the passengers of a vehicle (TDynamicObject::LoadExchangeWaitTime()): a unit hauled dead has
// no battery to open its doors with, and held the train there for good

namespace {

constexpr std::string_view unit{"Param. Category=train M=40000 Vmax=160\n"
                                "Load: MaxLoad=100 LoadQ=pcs LoadAccepted=passengers LoadSpeed=5 UnLoadSpeed=5\n"
                                "Dimensions: L=24 H=4.2 W=2.8 Cx=0.5\n"
                                "Wheels: D=0.85 Tw=1.435 Axle=2'2' BearingType=Roll\n"
                                "Brake: BrakeValve=ESt3 NBpA=2 MaxBP=3.8 BCN=1 BCR=0.2 BCD=0.15 BCM=4 BVV=100\n"
                                "Cntrl. BrakeSystem=Pneumatic BrakeDelays=GP\n"};
// the doors of the 36WEa: opened by the passengers or the driver, which takes 24 V
constexpr std::string_view poweredDoors{"Doors: OpenCtrl=Mixed CloseCtrl=DriverCtrl DoorMaxShiftL=0.7 DoorMaxShiftR=0.7 DoorNeedPermit=Yes\n"};
// those of an old coach, opened by hand
constexpr std::string_view manualDoors{"Doors: OpenCtrl=Passenger CloseCtrl=Passenger DoorMaxShiftL=0.7 DoorMaxShiftR=0.7\n"};

constexpr int bothPlatforms{3};

} // namespace

TEST_CASE("load exchange: doors which need the battery leave nothing to wait for with it off")
{
	test::Cab made{std::string{unit} + std::string{poweredDoors}};
	auto &vehicle{made.vehicle()};
	auto &physics{made.physics()};
	REQUIRE(physics.Doors.range > 0.f);
	REQUIRE(physics.Doors.voltage == 24.f);

	// nobody gets on or off
	physics.lowVoltage.SetBatteryOnForTest(true);
	physics.lowVoltage.Set24vAvailableForTest(true);
	CHECK(vehicle.LoadExchangeWaitTime() == 0.f);

	// ten passengers at five a second, through the doors of both sides; the doors are still to open
	vehicle.LoadExchange(0, 10, bothPlatforms);
	CHECK(vehicle.LoadExchangeWaitTime() == doctest::Approx(1.f));

	// the voltage gone with the battery on may be back in a moment
	physics.lowVoltage.Set24vAvailableForTest(false);
	CHECK(vehicle.LoadExchangeWaitTime() == doctest::Approx(1.f));

	physics.lowVoltage.SetBatteryOnForTest(false);
	CHECK(vehicle.LoadExchangeWaitTime() == 0.f);
	// the exchange isn't over, though: the vehicle is still counted on the main thread, where a model of a load can be loaded
	// (exchangesLoad() of vehicle/dynamic/vehicletable.cpp)
	CHECK(vehicle.LoadExchangeTime() == doctest::Approx(1.f));
}

TEST_CASE("load exchange: a door left open without the voltage lets the passengers through, and is waited for")
{
	test::Cab made{std::string{unit} + std::string{poweredDoors}};
	auto &vehicle{made.vehicle()};
	auto &physics{made.physics()};
	vehicle.LoadExchange(0, 10, bothPlatforms);
	physics.Doors.instances[VehicleSide::left].is_open = true;
	physics.lowVoltage.SetBatteryOnForTest(false);
	REQUIRE_FALSE(physics.doors_powered());
	CHECK(vehicle.LoadExchangeWaitTime() == doctest::Approx(2.f)); // through one side
}

TEST_CASE("load exchange: doors opened by hand need no voltage")
{
	test::Cab made{std::string{unit} + std::string{manualDoors}};
	auto &vehicle{made.vehicle()};
	REQUIRE(made.physics().Doors.voltage == 0.f);
	made.physics().lowVoltage.SetBatteryOnForTest(false);
	vehicle.LoadExchange(0, 10, bothPlatforms);
	CHECK(vehicle.LoadExchangeWaitTime() == doctest::Approx(1.f));
}
