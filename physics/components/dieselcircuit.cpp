/*
This Source Code Form is subject to the
terms of the Mozilla Public License, v.
2.0. If a copy of the MPL was not
distributed with this file, You can
obtain one at
http://mozilla.org/MPL/2.0/.
*/

#include "stdafx.h"
#include "physics/components/dieselcircuit.h"

#include <algorithm>
#include <cmath>

namespace
{

// the alternator with its rectifier at the revolutions and the excitation of a step, as what feeds the groups
class AlternatorSource final : public physics::MotorGroups::Source
{
  public:
	AlternatorSource(physics::RectifiedAlternator const &alternator, double const alternatorRpm, double const excitation)
	    : alternator{alternator}, alternatorRpm{alternatorRpm}, excitation{excitation}
	{
	}
	double Voltage(double const current) const override { return alternator.Voltage(alternatorRpm, excitation, current); }
	double Slope(double const current) const override { return alternator.Slope(alternatorRpm, excitation, current); }
	double OpenVoltage() const override { return alternator.Voltage(alternatorRpm, excitation, 0.0); }

  private:
	physics::RectifiedAlternator const &alternator;
	double alternatorRpm;
	double excitation;
};

} // namespace

double physics::DieselElectricCircuit::Schedule(int const position) const
{
	if (config.schedule.empty())
	{
		return 0.0;
	}
	return config.schedule[static_cast<std::size_t>(std::clamp(position, 0, static_cast<int>(config.schedule.size()) - 1))];
}

void physics::DieselElectricCircuit::Restore(State const &saved)
{
	generator.Restore(saved.generator);
	regulator.Restore(saved.regulator);
	groups.Restore(saved.groups);
	weakening.Restore(saved.weakening);
	voltageRelays.Restore(saved.voltageRelays);
	idleCauses = saved.idleCauses;
	last = saved.last;
	shaftPower = saved.shaftPower;
	excitation.Restore(saved.excitation);
	shunting.Restore(saved.shunting);
	slipLatched = saved.slipLatched;
}

namespace
{

// how the machines the engine blows cool at its revolutions, of their continuous rating: the heat taken goes with the
// flow of the air to the power 0.8, the least what still air takes
constexpr double coolingExponent{0.8};
constexpr double leastCooling{0.15};

double engineBlown(double const engineRpm, double const ratedRpm)
{
	return ratedRpm > 0.0 ? std::max(std::pow(std::max(engineRpm, 0.0) / ratedRpm, coolingExponent), leastCooling) : 1.0;
}

} // namespace

void physics::DieselElectricCircuit::updateWithExciter(Inputs const &in)
{
	auto const &step{excitation.StepOf(in.position)};
	auto const allGroups{std::ranges::none_of(in.groupsOut, [](bool const Out) { return Out; })};
	oneGroup = false == allGroups;
	blowersMissing = false;
	auto const powered{in.contactors && step.contactors && false == IsIdleForced()};
	excited = powered && step.excited && false == in.excitationCut;
	// the wheel-slip relay holds itself until the controller is back under SlipResetPosition
	if (in.position < config.slipResetPosition)
	{
		slipLatched = false;
	}
	else if (groups.IsSlipping() && excited)
	{
		slipLatched = true;
	}
	auto const engineRpm{60.0 * in.engineRevolutions};
	auto const generatorRpm{engineRpm * generator.config.gearRatio};

	// the relays go by what the step before left
	shunting.Update(FieldShuntSequence::Inputs{
	    .fieldCurrent = generator.FieldCurrent(),
	    .generatorCurrent = last.current,
	    .excited = excited,
	    .oneGroup = oneGroup,
	    .manual = in.manualShunting,
	    .dt = in.dt,
	});
	excitation.Update(ExciterRegulation::Inputs{
	    .position = in.position,
	    .excited = excited,
	    .engineRpm = engineRpm,
	    .batteryVoltage = in.batteryVoltage,
	    .generatorFieldCurrent = generator.FieldCurrent(),
	    .generatorCurrent = last.current,
	    .seriesWindingResistance = generator.SeriesWindingResistance(),
	    .slipResistor = slipLatched || oneGroup,
	    .regulatorOut = in.regulatorOut,
	    .dt = in.dt,
	});
	generator.UpdateFieldFromExciter(excited ? excitation.Voltage() : 0.0, excited, last.voltage, in.dt);

	auto const cooling{engineBlown(engineRpm, groups.config.blowersSpeed)};
	MotorGroups::Inputs circuit{
	    .omega = in.motorOmega,
	    .generatorRpm = generatorRpm,
	    .ambient = in.ambient,
	    .blowers = in.blowers,
	    .dt = in.dt,
	    .bridgeIn = allGroups,
	    .cooling = cooling,
	};
	for (std::size_t g = 0; g < MotorGroups::maxGroups; ++g)
	{
		circuit.closed[g] = powered && false == groups.IsTripped(g) && false == in.groupsOut[g];
		circuit.shunted[g] = shunting.IsClosed(g);
	}
	last = groups.Update(circuit, generator, motor);
	generator.Heat(last.current, in.ambient, in.dt, cooling);
	shaftPower = generator.ShaftPower(generatorRpm, last.current) + excitation.ShaftPower(generator.FieldCurrent());
}

void physics::DieselElectricCircuit::updateIdleContactor(Inputs const &in)
{
	if (in.position <= 0)
	{
		// the controller back at 0 drops the contactor and the overcurrent relays
		idleCauses = {};
		groups.ResetOvercurrent();
		return;
	}
	idleCauses.Add(in.idleCauses);
	idleCauses.overcurrent = idleCauses.overcurrent || groups.IsAnyTripped();
}

physics::MotorGroups::Inputs physics::DieselElectricCircuit::groupInputs(Inputs const &in, bool const powered, double const generatorRpm) const
{
	MotorGroups::Inputs circuit{
	    .omega = in.motorOmega,
	    .stage = Stage(),
	    .generatorRpm = generatorRpm,
	    .ambient = in.ambient,
	    .blowers = in.blowers,
	    .dt = in.dt,
	};
	for (std::size_t g = 0; g < MotorGroups::maxGroups; ++g)
	{
		circuit.closed[g] = powered && false == groups.IsTripped(g) && false == in.groupsOut[g];
	}
	return circuit;
}

void physics::DieselElectricCircuit::updateOnAlternator(Inputs const &in, bool const powered)
{
	auto const alternatorRpm{60.0 * in.engineRevolutions * alternator.config.gearRatio};
	AlternatorSource const source{alternator, alternatorRpm, excited ? regulator.Excitation() : 0.0};
	last = groups.Update(groupInputs(in, powered, alternatorRpm), source, motor);
	shaftPower = alternator.ShaftPower(last.voltage, last.current);
	if (voltageRelays.IsDefined())
	{
		voltageRelays.Update(FieldVoltageRelays::Inputs{
		    .voltage = last.voltage,
		    .allowed = excited,
		    .stages = std::min(in.stages, groups.Stages()),
		    .dt = in.dt,
		});
	}
}

void physics::DieselElectricCircuit::Update(Inputs const &in)
{
	if (false == IsDefined() || in.dt <= 0.0)
	{
		return;
	}
	updateIdleContactor(in);
	if (HasExciter())
	{
		updateWithExciter(in);
		return;
	}
	blowersMissing = config.idleWithoutBlowers && false == in.blowers;
	auto const powered{in.contactors && in.position >= 1};
	auto const allGroups{std::ranges::none_of(in.groupsOut, [](bool const Out) { return Out; })};
	auto const holdsLoad{in.position >= regulator.config.firstPosition};
	// the excitation contactor: not with the emergency contactor picked up, nor with the vehicle's protection cutting the
	// excitation; with the engine held at idling only on the positions the regulator doesn't hold the load at
	excited = powered && false == IsIdleForced() && false == in.excitationCut && (false == blowersMissing || false == holdsLoad);
	regulator.Update(FieldRegulator::Inputs{
	    .rack = in.rack,
	    .schedule = in.rackSchedule,
	    .regulating = holdsLoad && excited && false == IsEngineHeldIdling(),
	    .towardsMinimum = in.boostLimited && regulator.config.boostProtection,
	    .slipping = groups.IsSlipping(),
	    .current = last.current,
	    .revolutionsShortfall = in.revolutionsShortfall,
	    .dt = in.dt,
	});
	if (alternator.IsDefined())
	{
		updateOnAlternator(in, powered);
		return;
	}
	auto const generatorRpm{60.0 * in.engineRevolutions * generator.config.gearRatio};
	generator.UpdateField(CompoundGenerator::FieldInputs{
	    .supplyVoltage = generator.SupplyVoltage(generatorRpm),
	    .excited = excited,
	    .rheostat = regulator.Resistance(),
	    .position = in.position,
	    .allGroups = allGroups,
	    .terminalVoltage = last.voltage,
	    .dt = in.dt,
	});

	last = groups.Update(groupInputs(in, powered, generatorRpm), generator, motor);
	generator.Heat(last.current, in.ambient, in.dt);
	shaftPower = generator.ShaftPower(generatorRpm, last.current);

	FieldWeakeningRelays::Inputs relays{
	    .generatorCurrent = last.current,
	    .blockContact = weakening.config.blockPlate <= 0 || regulator.ContactClosed(weakening.config.blockPlate),
	    // not with a group of motors out: the current of the others would trip their relays
	    .allowed = excited && allGroups,
	    .stages = std::min(in.stages, groups.Stages()),
	    .dt = in.dt,
	};
	for (std::size_t stage = 0; stage < FieldWeakeningRelays::maxStages; ++stage)
	{
		relays.stageContacts[stage] = weakening.config.stagePlates[stage] > 0 && regulator.ContactClosed(weakening.config.stagePlates[stage]);
	}
	weakening.Update(relays);
}
