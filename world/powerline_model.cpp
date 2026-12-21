/*
This Source Code Form is subject to the
terms of the Mozilla Public License, v.
2.0. If a copy of the MPL was not
distributed with this file, You can
obtain one at
http://mozilla.org/MPL/2.0/.
*/

#include "world/powerline_model.h"

#include "world/powerline_profile.h"

#include <glm/gtc/matrix_transform.hpp>

#include <algorithm>
#include <array>
#include <cctype>
#include <cmath>
#include <cstdint>
#include <format>
#include <limits>
#include <numbers>
#include <stdexcept>

namespace powerline
{

namespace
{

glm::ivec3 const concrete{168, 166, 160};
glm::ivec3 const steel{150, 155, 160};
glm::ivec3 const porcelain{120, 70, 45};
glm::ivec3 const housing{118, 122, 126};
glm::ivec3 const bowlUnlit{205, 205, 200};

// the part of the pole in the ground which is drawn too, so it doesn't float over a ground lower than where it stands
double constexpr buriedShown{0.5};
// the plate at the foot of a steel pole on a flange: where the maker doesn't give it, it's drawn round the anchor bolts of its foundation,
// this far past them each way, and this thick (metres)
double constexpr plateMargin{0.05};
double constexpr plateThickness{0.02};
// how far the top of the foundation of a flange pole stands over the ground, as such foundations do: not in its plane, where
// the two would flicker against each other (metres)
double constexpr foundationProud{0.02};
// sides of a round pole and of a tube of an arm
int constexpr poleSides{16};
int constexpr tubeSides{8};
// the straight pieces a bend of an arm is drawn with
int constexpr bendPieces{4};
// an arm of a pole of a line goes on its side this far below its top (a lighting pole takes it on its top), or lower to
// keep clear of the conductors
double constexpr armBelowTop{0.6};
// the clearances of the catalogue the fittings keep: an arm with its luminaire below the lowest conductor, and the lowest
// fixing of a conductor or an arm over the ground
std::string_view constexpr armClearance{"arm_conductors"};
std::string_view constexpr groundClearance{"fittings_ground"};
// the share of the side of a ZN pole, along the line, each of its two branches takes where it's open between them
double constexpr branchShare{0.3};
// the cone of a luminaire whose sheet gives none, the whole of it (degrees)
double constexpr defaultFalloff{120.0};
// how far the light reaches, for the renderers which want it (metres)
double constexpr lightReach{50.0};
// a little below the bowl, so the light isn't inside the luminaire
double constexpr belowBowl{0.01};
// the bars holding the poles of a splayed assembly: how thick, and how far below the top the one between their tops is (metres).
// The sources give a wedge and a brace, not their sections: as wide as the ZN poles at the top, and where the clamp of a bundle
// is, so it's held by something
double constexpr tieWidth{0.1};
double constexpr wedgeDrop{0.35};
// the pulls of the conductors on a pole cancel out below this share of one of them: the pole stands in the straight
double constexpr noPull{0.05};

double radians(double const Degrees)
{
	return Degrees * std::numbers::pi / 180.0;
}

// Vector turned by Angle (radians) round the unit Axis, the right-hand way
glm::dvec3 turned(glm::dvec3 const &Vector, glm::dvec3 const &Axis, double const Angle)
{
	return Vector * std::cos(Angle) + glm::cross(Axis, Vector) * std::sin(Angle) + Axis * glm::dot(Axis, Vector) * (1.0 - std::cos(Angle));
}

// how far from the axis of the pole its face is, going out the way of Heading (radians) at a section
double faceDistance(Section const &At, double const Heading)
{
	if (At.shape == SectionShape::round)
	{
		return 0.5 * At.across;
	}
	// a rectangle: whichever of its sides the way meets first
	auto const alongWay{std::abs(std::sin(Heading))};
	auto const acrossWay{std::abs(std::cos(Heading))};
	auto const alongLimit{alongWay > 1e-9 ? 0.5 * At.along / alongWay : std::numeric_limits<double>::infinity()};
	auto const acrossLimit{acrossWay > 1e-9 ? 0.5 * At.across / acrossWay : std::numeric_limits<double>::infinity()};
	return std::min(alongLimit, acrossLimit);
}

// the round of an angle to the whole degree
double wholeDegrees(double const Degrees)
{
	return std::round(Degrees);
}

// a turn as a whole degree from 0 up to 360
double wholeTurn(double const Degrees)
{
	auto const turn{wholeDegrees(Degrees - 360.0 * std::floor(Degrees / 360.0))};
	return turn >= 360.0 ? turn - 360.0 : turn;
}

std::optional<PoleProfile> profileOf(Catalog const &Catalogue, PoleSpec const &Spec)
{
	switch (Spec.family)
	{
	case PoleFamily::spun:
		if (auto const *pole{Catalogue.FindSpun(Spec.code)}; pole != nullptr)
		{
			return PoleProfile::Of(*pole);
		}
		break;
	case PoleFamily::zn:
		if (auto const *pole{Catalogue.FindZn(Spec.code)}; pole != nullptr)
		{
			return PoleProfile::Of(*pole);
		}
		break;
	case PoleFamily::lighting:
		if (auto const *pole{Catalogue.FindLighting(Spec.code)}; pole != nullptr)
		{
			return PoleProfile::Of(*pole);
		}
		break;
	case PoleFamily::steel:
		if (auto const *pole{Catalogue.FindSteel(Spec.code)}; pole != nullptr)
		{
			return PoleProfile::Of(*pole);
		}
		break;
	case PoleFamily::assembly:
		// the one its poles are
		if (auto const *pole{Catalogue.FindAssembly(Spec.code)}; pole != nullptr)
		{
			return PoleProfile::Of(*Catalogue.FindZn(pole->of));
		}
		break;
	}
	return std::nullopt;
}

// a pole of a structure where it stands: from its butt along its axis to its top, its sides along and across
struct Shaft
{
	glm::dvec3 butt{0.0};
	glm::dvec3 axis{0.0, 1.0, 0.0};
	glm::dvec3 along{1.0, 0.0, 0.0};
	glm::dvec3 across{0.0, 0.0, 1.0};
	double buried{0.0}; // m of it in the ground, along it
};

// what carries the fittings: one pole, or the poles of an assembly, all of the same profile
struct Structure
{
	PoleProfile profile;
	std::vector<Shaft> shafts;
};

Shaft uprightShaft(double const Depth)
{
	return {.butt = {0.0, -Depth, 0.0}, .buried = Depth};
}

// the pole from its butt to where its axis ends, its sides across it as given and along the way it leans
Shaft leantShaft(glm::dvec3 const &Butt, glm::dvec3 const &Head, glm::dvec3 const &Across)
{
	auto const axis{glm::normalize(Head - Butt)};
	return {.butt = Butt, .axis = axis, .along = glm::normalize(glm::cross(axis, Across)), .across = Across, .buried = -Butt.y / axis.y};
}

// the steel pole of the spec standing on a flange; null for any other
SteelPole const *flangePole(Catalog const &Catalogue, PoleSpec const &Spec)
{
	if (Spec.family != PoleFamily::steel)
	{
		return nullptr;
	}
	auto const *pole{Catalogue.FindSteel(Spec.code)};
	return pole != nullptr && pole->mount == SteelMount::flange ? pole : nullptr;
}

// how deep the pole is set when the spec doesn't say: the maker's own depth of a steel pole (0 on a flange: it stands on its
// foundation), the embedment of its family for the others
// the colour of the shaft: concrete, galvanised steel, or the finish the catalogue gives a metal pole
glm::ivec3 shaftColour(Catalog const &Catalogue, PoleSpec const &Spec)
{
	if (Spec.family != PoleFamily::steel)
	{
		return concrete;
	}
	if (auto const *pole{Catalogue.FindSteel(Spec.code)}; pole != nullptr && pole->colour.has_value())
	{
		auto const &[red, green, blue]{*pole->colour};
		return {red, green, blue};
	}
	return steel;
}

std::optional<double> defaultDepth(Catalog const &Catalogue, PoleSpec const &Spec)
{
	if (Spec.family == PoleFamily::steel)
	{
		auto const *pole{Catalogue.FindSteel(Spec.code)};
		return pole != nullptr ? std::optional{pole->depth} : std::nullopt;
	}
	if (Spec.family == PoleFamily::assembly)
	{
		auto const *pole{Catalogue.FindAssembly(Spec.code)};
		return pole != nullptr ? std::optional{pole->depth} : std::nullopt;
	}
	return Catalogue.EmbedmentDepth(Spec.family);
}

// a square block Side wide round the axis of the pole, from Bottom up to Top (y from the ground)
void squareBlock(t3d::Builder const &Builder, double const Side, double const Bottom, double const Top)
{
	auto const half{0.5 * Side};
	Builder.Solid({glm::dvec3{-half, Bottom, -half}, glm::dvec3{half, Bottom, -half}, glm::dvec3{half, Bottom, half}, glm::dvec3{-half, Bottom, half}, glm::dvec3{-half, Top, -half},
	               glm::dvec3{half, Top, -half}, glm::dvec3{half, Top, half}, glm::dvec3{-half, Top, half}});
}

// the foot of a steel pole on a flange: the square top of its foundation a little over the ground, drawn down into it as far
// as the butt of a pole set in the ground is, and the plate on it round the bolts. The shaft still starts at the ground, inside
// the foundation, so the pole stands as high as its maker says
void buildFlange(t3d::Model &Model, SteelPole const &Pole)
{
	t3d::Builder const foundation{Model.Mesh("foundation", "pole", {}, concrete), 1.0};
	squareBlock(foundation, Pole.plinth, -buriedShown, foundationProud);
	t3d::Builder const plate{Model.Mesh("fittings", "pole", {}, steel), 1.0};
	squareBlock(plate, Pole.plate > 0.0 ? Pole.plate : Pole.bolts + 2.0 * plateMargin, foundationProud, foundationProud + plateThickness);
}

// a block of the pole between two heights above its butt, the section of each end given
void rectangleBlock(t3d::Builder const &Builder, Shaft const &Of, double const Bottom, double const Top, Section const &Low, Section const &High, double const From, double const To)
{
	// From/To: the share of the side along the line (x) the block takes, from -1/2 to 1/2 of it
	auto const corner = [&Of](double const Height, Section const &At, double const X, double const Z) {
		return Of.butt + Of.axis * Height + Of.along * (X * At.along) + Of.across * (Z * At.across);
	};
	Builder.Solid({corner(Bottom, Low, From, -0.5), corner(Bottom, Low, To, -0.5), corner(Bottom, Low, To, 0.5), corner(Bottom, Low, From, 0.5), corner(Top, High, From, -0.5),
	               corner(Top, High, To, -0.5), corner(Top, High, To, 0.5), corner(Top, High, From, 0.5)});
}

// a pole of the structure, piece by piece between the heights its shape changes at
void buildShaft(t3d::Builder const &Builder, PoleProfile const &Profile, Shaft const &Of)
{
	auto const lowest{Of.buried - std::min(Of.buried, buriedShown)};
	auto breaks{Profile.Breaks()};
	std::erase_if(breaks, [lowest](double const Height) { return Height < lowest; });
	breaks.insert(breaks.begin(), lowest);
	for (std::size_t i = 0; i + 1 < breaks.size(); ++i)
	{
		auto const from{breaks[i]};
		auto const to{breaks[i + 1]};
		if (to - from < 1e-4)
		{
			continue;
		}
		// the sections just inside the piece: a step or an opening starts right at its end
		auto const low{Profile.At(from + 1e-6)};
		auto const high{Profile.At(to - 1e-6)};
		if (low.shape == SectionShape::round)
		{
			Builder.Frustum({.base = Of.butt + Of.axis * from,
			                 .axis = Of.axis,
			                 .length = to - from,
			                 .baseRadius = 0.5 * low.across,
			                 .topRadius = 0.5 * high.across,
			                 .segments = poleSides,
			                 .uRepeat = 1.0,
			                 .caps = (i == 0 || i + 2 == breaks.size())});
			continue;
		}
		if (Profile.At(0.5 * (from + to)).open)
		{
			// the two branches, at the sides of the pole along the line
			rectangleBlock(Builder, Of, from, to, low, high, -0.5, -0.5 + branchShare);
			rectangleBlock(Builder, Of, from, to, low, high, 0.5 - branchShare, 0.5);
			continue;
		}
		rectangleBlock(Builder, Of, from, to, low, high, -0.5, 0.5);
	}
}

// the strut from its foot in the ground to Meets, on the pole it's leant against, out of it the way of Out; nullopt when the pole
// it's made of is too short to reach there
std::optional<Shaft> strutShaft(PoleAssembly const &Assembly, double const Length, glm::dvec3 const &Meets, glm::dvec3 const &Out)
{
	auto const rise{Meets.y + Assembly.strutDepth};
	if (rise >= Length)
	{
		return std::nullopt;
	}
	auto const butt{Meets + Out * std::sqrt(Length * Length - rise * rise) - glm::dvec3{0.0, rise, 0.0}};
	return leantShaft(butt, Meets, glm::normalize(glm::cross(Out, glm::dvec3{0.0, 1.0, 0.0})));
}

// the poles of an assembly set Depth into the ground, its top Height over it, turned by Legs (degrees); empty when they can't
// meet as it says
std::vector<Shaft> assemblyShafts(PoleAssembly const &Assembly, PoleProfile const &Profile, double const Depth, double const Height, double const Legs)
{
	using enum AssemblyLayout;
	glm::dvec3 const upright{0.0, 1.0, 0.0};
	auto const x{turned({1.0, 0.0, 0.0}, upright, radians(Legs))};
	auto const z{turned({0.0, 0.0, 1.0}, upright, radians(Legs))};
	auto const butt{Profile.At(0.0)};
	auto const head{Profile.At(Profile.Length())};
	std::vector<Shaft> shafts;
	for (auto const side : {-1.0, 1.0})
	{
		if (Assembly.layout == twin)
		{
			// face to face all the way up: the bolts of the twins of the catalogues are as long as both of them are wide
			shafts.push_back(leantShaft(z * (side * 0.5 * butt.across) - upright * Depth, z * (side * 0.5 * head.across) + upright * Height, z));
		}
		else if (Assembly.layout != strut)
		{
			auto const top{side * 0.5 * (head.along + Assembly.wedge)};
			auto const foot{top + side * Profile.Length() * std::sin(radians(Assembly.splay))};
			shafts.push_back(leantShaft(x * foot - upright * Depth, x * top + upright * Height, z));
		}
	}
	if (Assembly.layout == strut)
	{
		shafts.push_back({.butt = {0.0, -Depth, 0.0}, .along = x, .across = z, .buried = Depth});
	}
	if (Assembly.layout == strut || Assembly.layout == tripod)
	{
		auto const meets{Height - Assembly.strutDrop};
		// on the face of the upright pole; between the tops of a tripod's
		auto const out{Assembly.layout == strut ? x : -z};
		auto const face{Assembly.layout == strut ? 0.5 * Profile.At(meets + Depth).along : 0.0};
		auto const strutPole{strutShaft(Assembly, Profile.Length(), upright * meets + out * face, out)};
		if (false == strutPole.has_value())
		{
			return {};
		}
		shafts.push_back(*strutPole);
	}
	return shafts;
}

// the steel holding the poles of a splayed assembly: the wedge between their tops, and the brace
void buildTies(t3d::Model &Model, PoleAssembly const &Assembly, Structure const &Of, double const Height)
{
	if (Assembly.layout != AssemblyLayout::splayed && Assembly.layout != AssemblyLayout::tripod)
	{
		return;
	}
	t3d::Builder const ties{Model.Mesh("fittings", "pole", {}, steel), 1.0};
	auto const pointAt = [&Of](std::size_t const Index, double const Y) {
		auto const &shaft{Of.shafts[Index]};
		return shaft.butt + shaft.axis * ((Y - shaft.butt.y) / shaft.axis.y);
	};
	ties.Bar(pointAt(0, Height - wedgeDrop), pointAt(1, Height - wedgeDrop), tieWidth, tieWidth);
	if (Assembly.brace > 0.0)
	{
		ties.Bar(pointAt(0, Height - Assembly.brace), pointAt(1, Height - Assembly.brace), tieWidth, tieWidth);
	}
}

// how far out of the axis of the pole the face of the structure is at a height above the ground, going out the way of Heading
// (radians)
double faceOut(Structure const &Of, double const Height, double const Heading)
{
	glm::dvec3 const out{std::sin(Heading), 0.0, std::cos(Heading)};
	double reach{0.0};
	for (auto const &shaft : Of.shafts)
	{
		auto const up{(Height - shaft.butt.y) / shaft.axis.y};
		if (up > Of.profile.Length())
		{
			continue; // a strut ends below
		}
		auto const middle{shaft.butt + shaft.axis * up};
		auto const heading{std::atan2(glm::dot(out, shaft.along), glm::dot(out, shaft.across))};
		reach = std::max(reach, glm::dot(middle, out) + faceDistance(Of.profile.At(up), heading));
	}
	return reach;
}

bool buildClamp(t3d::Model &Model, Catalog const &Catalogue, std::string const &Code, Structure const &On, BuiltPole &Pole)
{
	auto const *clamp{Catalogue.FindClamp(Code)};
	if (clamp == nullptr)
	{
		Pole.error = std::format("the clamp {} isn't in the catalogue", Code);
		return false;
	}
	auto const y{Pole.height - clamp->drop};
	auto const face{faceOut(On, y, 0.0)};
	t3d::Builder const builder{Model.Mesh("fittings", "pole", {}, steel), 1.0};
	auto const halfWidth{0.5 * clamp->width};
	auto const out{face + clamp->offset};
	builder.Solid({glm::dvec3{-halfWidth, y - clamp->height, face}, glm::dvec3{halfWidth, y - clamp->height, face}, glm::dvec3{halfWidth, y - clamp->height, out},
	               glm::dvec3{-halfWidth, y - clamp->height, out}, glm::dvec3{-halfWidth, y, face}, glm::dvec3{halfWidth, y, face}, glm::dvec3{halfWidth, y, out}, glm::dvec3{-halfWidth, y, out}});
	Pole.attachments.emplace_back(0.0, y - clamp->height, out);
	return true;
}

bool buildCrossarm(t3d::Model &Model, Catalog const &Catalogue, std::string const &Code, BuiltPole &Pole)
{
	auto const *arm{Catalogue.FindCrossarm(Code)};
	if (arm == nullptr)
	{
		Pole.error = std::format("the crossarm {} isn't in the catalogue", Code);
		return false;
	}
	auto const y{Pole.height - arm->drop};
	t3d::Builder const beam{Model.Mesh("fittings", "pole", {}, steel), 1.0};
	beam.Bar({0.0, y, -0.5 * arm->length}, {0.0, y, 0.5 * arm->length}, arm->section, arm->section);
	t3d::Builder const insulators{Model.Mesh("insulators", "pole", {}, porcelain), 1.0};
	auto const seat{y + arm->section};
	for (auto const position : arm->positions)
	{
		insulators.Frustum({.base = {0.0, seat, position},
		                    .axis = {0.0, 1.0, 0.0},
		                    .length = arm->insulatorHeight,
		                    .baseRadius = 0.5 * arm->insulatorDiameter,
		                    .topRadius = 0.3 * arm->insulatorDiameter,
		                    .segments = tubeSides,
		                    .uRepeat = 1.0,
		                    .caps = true});
		Pole.attachments.emplace_back(0.0, seat + arm->insulatorHeight, position);
	}
	return true;
}

// the axis of an arm, from its foot: up the head, round the bend, then out at its tilt to its reach
std::vector<glm::dvec3> armAxis(Arm const &Arm, glm::dvec3 const &Foot, glm::dvec3 const &Out)
{
	std::vector<glm::dvec3> points{Foot, Foot + glm::dvec3{0.0, Arm.vertical, 0.0}};
	auto const tilt{radians(Arm.tilt)};
	auto const turn{0.5 * std::numbers::pi - tilt};
	auto const piece{Arm.bend * turn / bendPieces};
	for (int i = 1; i <= bendPieces; ++i)
	{
		// the way of the piece, halfway through its turn
		auto const angle{0.5 * std::numbers::pi - turn * (i - 0.5) / bendPieces};
		points.push_back(points.back() + (Out * std::cos(angle) + glm::dvec3{0.0, std::sin(angle), 0.0}) * piece);
	}
	auto const reached{glm::dot(points.back() - Foot, Out)};
	if (auto const rest{Arm.reach - reached}; rest > 0.0)
	{
		points.push_back(points.back() + (Out * std::cos(tilt) + glm::dvec3{0.0, std::sin(tilt), 0.0}) * (rest / std::cos(tilt)));
	}
	return points;
}

// the corners of a box of the luminaire hanging from the end of the arm: its axis Along, its side Side, its height down
std::array<glm::dvec3, 8> luminaireBox(glm::dvec3 const &End, glm::dvec3 const &Along, glm::dvec3 const &Side, glm::dvec3 const &Up, Luminaire const &Lamp)
{
	auto const half{Side * (0.5 * Lamp.width)};
	auto const length{Along * Lamp.length};
	auto const height{Up * Lamp.height};
	return {End - height - half, End - height - half + length, End - height + half + length, End - height + half, End - half, End - half + length, End + half + length, End + half};
}

// the tilt the luminaire is set at on its arm: the asked one, in the range of its sheet, or the lowest of the range;
// nullopt when the asked one isn't in it
std::optional<double> lampTilt(Luminaire const &Lamp, LampSpec const &Spec)
{
	auto const tilt{Spec.tilt.value_or(Lamp.tiltFrom)};
	if (tilt < Lamp.tiltFrom || tilt > Lamp.tiltTo)
	{
		return std::nullopt;
	}
	return tilt;
}

// what's wrong with how the lamp is asked to sit on its arm; empty: nothing
std::string lampFault(Arm const &Arm, Luminaire const &Lamp, LampSpec const &Spec)
{
	auto const tilt{lampTilt(Lamp, Spec)};
	if (false == tilt.has_value())
	{
		return std::format("the luminaire {} is set at {} to {} degrees on its arm, not {}", Lamp.info.code, Lamp.tiltFrom, Lamp.tiltTo, Spec.tilt.value_or(0.0));
	}
	if (Arm.tilt + *tilt > SteepestLamp)
	{
		return std::format("the luminaire {} on the arm {} is tilted {} degrees, more than {}", Lamp.info.code, Arm.info.code, Arm.tilt + *tilt, SteepestLamp);
	}
	if (std::abs(Spec.roll) > MountingSlack || std::abs(Spec.turn) > MountingSlack)
	{
		return std::format("the luminaire {} is rolled {} and turned {} degrees, more than the {} of its mounting", Lamp.info.code, Spec.roll, Spec.turn, MountingSlack);
	}
	return {};
}

// the arm and the luminaire of a lamp, as found in the catalogue
struct LampParts
{
	Arm const *arm{nullptr};
	Luminaire const *luminaire{nullptr};
};

// where a luminaire is mounted: the end of its arm, the axis it's turned along and its up
struct LuminaireMount
{
	glm::dvec3 end;
	glm::dvec3 along;
	glm::dvec3 up;
};

// the luminaire as the model of the game it's drawn with, taken in on the end of its arm turned along it (Mount), lit as
// light_on<Index + 1>; its light shines from its lamp where the model shows it (Taken), else from under the middle of its
// body. The light is under a part of the model taken in, so it's written in the frame of the mount
void takeLuminaire(t3d::Model &Model, Luminaire const &Lamp, std::size_t const Index, LuminaireMount const &Mount, double const ReferenceIntensity, LampModel const &Taken)
{
	auto const &End{Mount.end};
	auto const &Along{Mount.along};
	auto const &Up{Mount.up};
	auto const number{std::format("{:02}", Index + 1)};
	auto &mount{Model.Mesh(std::format("lamp{}.mount", Index + 1), "luminaires")};
	mount.frame = t3d::Frame{End, Along, Up};
	// an include is opened from the folder of the game, not from models/
	auto const file{Taken.file.empty() ? "models/" + Lamp.model + ".t3d" : Taken.file};
	t3d::Inclusion taken{file, mount.name, {"1", number}, {"light_on" + number, "light_off" + number}};
	if (false == Lamp.skin.empty())
	{
		taken.args.push_back(Lamp.skin);
	}
	Model.Include(taken);
	auto const cone{ConeOf(Lamp)};
	auto const colour{Lamp.colour.has_value() ? glm::dvec3{(*Lamp.colour)[0], (*Lamp.colour)[1], (*Lamp.colour)[2]} : ColourOf(Lamp.cct)};
	// the y of the model taken in, as the frame of the mount turns it
	auto const across{glm::cross(Up, Along)};
	auto const position{Taken.lamp.has_value() ? End + Along * Taken.lamp->x + across * Taken.lamp->y + Up * Taken.lamp->z : End + Along * (0.65 * Lamp.length) - Up * (0.5 * Lamp.height + belowBowl)};
	Model.Light({.name = std::format("lamp{}.star", Index + 1),
	             .parent = "light_on" + number,
	             .position = position,
	             .direction = -Up,
	             .colour = colour,
	             .falloffAngle = cone.falloff,
	             .hotspotAngle = cone.hotspot,
	             .hotspotPower = HotspotPowerOf(Lamp, ReferenceIntensity),
	             .farDecayRadius = lightReach,
	             .maxDistance = -1.0,
	             .minDistance = 0.0,
	             .within = t3d::Frame{End, Along, Up}});
}

// the lamp on the arm from its foot; Index numbers its bowls and its light. Taken: the luminaire is the model of the game
// it names (takeLuminaire()), not a box
void buildLamp(t3d::Model &Model, LampParts const &Parts, LampSpec const &Spec, std::size_t const Index, glm::dvec3 const &Foot, double const ReferenceIntensity,
               std::optional<LampModel> const &Taken = std::nullopt)
{
	auto const &arm{*Parts.arm};
	auto const &lamp{*Parts.luminaire};
	auto const heading{radians(Spec.heading)};
	glm::dvec3 const out{std::sin(heading), 0.0, std::cos(heading)};
	auto const axis{armAxis(arm, Foot, out)};
	// one tube along the whole arm, its pieces meeting in the bend without a gap
	t3d::Builder const tube{Model.Mesh("arms", "pole", {}, steel), 1.0};
	tube.Tube(axis, 0.5 * arm.tube, tubeSides, 1.0, true);
	// the luminaire on the end of the arm, tilted up by the arm and by itself, then as it's mounted: turned aside round
	// the upright and rolled about its own axis
	glm::dvec3 const upright{0.0, 1.0, 0.0};
	auto const pitch{radians(arm.tilt + lampTilt(lamp, Spec).value_or(lamp.tiltFrom))};
	auto along{out * std::cos(pitch) + upright * std::sin(pitch)};
	auto side{glm::normalize(glm::cross(upright, out))};
	along = turned(along, upright, radians(Spec.turn));
	side = turned(side, upright, radians(Spec.turn));
	side = turned(side, along, radians(Spec.roll));
	auto const up{glm::cross(along, side)};
	auto const &end{axis.back()};
	t3d::Builder const body{Model.Mesh("luminaires", "pole", {}, housing), 1.0};
	if (Taken.has_value())
	{
		takeLuminaire(Model, lamp, Index, {end, along, up}, ReferenceIntensity, *Taken);
		return;
	}
	body.Solid(luminaireBox(end, along, side, up, lamp));
	// the bowl under the housing: lit with the light, grey without it. The meshes the lights switch hold the bowls of all
	// the lamps, each of its own colour
	auto const centre{end + along * (0.5 * lamp.length) - up * lamp.height};
	auto const halfLength{along * (0.4 * lamp.length)};
	auto const halfWidth{side * (0.4 * lamp.width)};
	auto const bowl = [&centre, &halfLength, &halfWidth, &up](t3d::MeshPart &Part)
	{
		t3d::Builder const face{Part, 1.0};
		face.Quad(centre - halfLength - halfWidth, centre + halfLength - halfWidth, centre + halfLength + halfWidth, centre - halfLength + halfWidth, -up);
	};
	auto const colour{ColourOf(lamp.cct)};
	Model.Mesh(t3d::LightOnName, "luminaires");
	Model.Mesh(t3d::LightOffName, "luminaires");
	auto &lit{Model.Mesh(std::format("bowl{}.on", Index + 1), t3d::LightOnName, {}, glm::ivec3{glm::round(colour)})};
	lit.selfIllum = t3d::SelfIllumAlways;
	bowl(lit);
	bowl(Model.Mesh(std::format("bowl{}.off", Index + 1), t3d::LightOffName, {}, bowlUnlit));
	auto const cone{ConeOf(lamp)};
	Model.Light({.name = std::format("lamp{}.star", Index + 1),
	             .parent = std::string{t3d::LightOnName},
	             .position = centre - up * belowBowl,
	             .direction = -up,
	             .colour = colour,
	             .falloffAngle = cone.falloff,
	             .hotspotAngle = cone.hotspot,
	             .hotspotPower = HotspotPowerOf(lamp, ReferenceIntensity),
	             .farDecayRadius = lightReach,
	             .maxDistance = -1.0,
	             .minDistance = 0.0});
}

// how high the arm with its luminaire reaches above its foot
double lampRise(LampParts const &Parts, LampSpec const &Spec)
{
	t3d::Model scratch;
	scratch.Mesh("pole");
	buildLamp(scratch, Parts, Spec, 0, glm::dvec3{0.0}, 1.0);
	auto top{0.0};
	for (auto const &part : scratch.Meshes())
	{
		for (auto const &point : part.points)
		{
			top = std::max(top, point.y);
		}
	}
	return top;
}

// the clearance of the catalogue, or the error saying it isn't there
std::optional<double> clearance(Catalog const &Catalogue, std::string_view Key, BuiltPole &Pole)
{
	auto const height{Catalogue.ClearanceHeight(Key)};
	if (false == height.has_value())
	{
		Pole.error = std::format("the clearance {} isn't in the catalogue", Key);
	}
	return height;
}

// the lamps stand on the head of the pole: a lighting or a steel pole carrying no conductors
bool lampsOnHead(PoleSpec const &Spec, BuiltPole const &Pole)
{
	return (Spec.family == PoleFamily::lighting || Spec.family == PoleFamily::steel) && Pole.attachments.empty();
}

// the lamps of the pole, each on its arm on the side of the pole (on its head when lampsOnHead()), clear
// below the conductors; false and the error of the pole set when one can't be
bool buildLamps(Catalog const &Catalogue, PoleSpec const &Spec, Structure const &On, BuiltPole &Pole, ModelThere const &LampModels)
{
	if (Spec.lamps.empty())
	{
		return true;
	}
	if (false == Catalogue.Light().has_value())
	{
		Pole.error = "the photometry isn't in the catalogue";
		return false;
	}
	auto const onHead{lampsOnHead(Spec, Pole)};
	// the highest the top of an arm with its luminaire may be: clear below the lowest conductor
	std::optional<double> clearTop;
	if (false == Pole.attachments.empty())
	{
		auto const gap{clearance(Catalogue, armClearance, Pole)};
		if (false == gap.has_value())
		{
			return false;
		}
		clearTop = std::ranges::min(Pole.attachments, {}, [](glm::dvec3 const &Point) { return Point.y; }).y - *gap;
	}
	for (std::size_t i = 0; i < Spec.lamps.size(); ++i)
	{
		auto const &spec{Spec.lamps[i]};
		LampParts const parts{Catalogue.FindArm(spec.arm), Catalogue.FindLuminaire(spec.luminaire)};
		if (parts.arm == nullptr || parts.luminaire == nullptr)
		{
			Pole.error = std::format("the arm {} or the luminaire {} isn't in the catalogue", spec.arm, spec.luminaire);
			return false;
		}
		if (auto fault{lampFault(*parts.arm, *parts.luminaire, spec)}; false == fault.empty())
		{
			Pole.error = std::move(fault);
			return false;
		}
		auto const heading{radians(spec.heading)};
		// on the head, or on the side below the top, and lower while the arm would rise too close to the conductors
		auto y{onHead ? Pole.height : Pole.height - armBelowTop};
		if (clearTop.has_value())
		{
			y = std::min(y, *clearTop - lampRise(parts, spec));
		}
		auto const face{onHead ? 0.0 : faceOut(On, y, heading)};
		glm::dvec3 const foot{std::sin(heading) * face, y, std::cos(heading) * face};
		Pole.feet.push_back(foot);
		// light_on01 onwards are the lamps' own, Light_On00 the boxes'
		std::optional<LampModel> taken;
		if (LampModels && false == parts.luminaire->model.empty() && i + 1 < MostLights)
		{
			taken = LampModels(*parts.luminaire);
		}
		buildLamp(Pole.model, parts, spec, i, foot, Catalogue.Light()->referenceIntensity, taken);
	}
	return true;
}

// nothing fixed to the pole is lower over the ground than the clearance of the catalogue. The lamps on the head of a pole
// carrying no conductors are left out: the clearance is for what hangs beside a pole over where things pass, and a park pole
// carries its lamp at 3 m
bool clearOfGround(Catalog const &Catalogue, PoleSpec const &Spec, BuiltPole &Pole)
{
	if (Pole.attachments.empty() && (Pole.feet.empty() || lampsOnHead(Spec, Pole)))
	{
		return true;
	}
	auto const lowest{clearance(Catalogue, groundClearance, Pole)};
	if (false == lowest.has_value())
	{
		return false;
	}
	if (auto const below = [&lowest](glm::dvec3 const &Point) { return Point.y < *lowest; };
		std::ranges::any_of(Pole.attachments, below) || std::ranges::any_of(Pole.feet, below))
	{
		Pole.error = std::format("the pole {} set {} m deep has its fittings lower than {} m over the ground", Spec.code, Pole.depth, *lowest);
		return false;
	}
	return true;
}

// buildLamps(), with a luminaire the model can't take in (a model or a skin that isn't a single word, which the
// catalogue lets through quoted) the error of the pole rather than an exception out of the load of the scenery
bool lampsBuilt(Catalog const &Catalogue, PoleSpec const &Spec, Structure const &On, BuiltPole &Pole, ModelThere const &LampModels)
{
	try
	{
		return buildLamps(Catalogue, Spec, On, Pole, LampModels);
	}
	catch (std::invalid_argument const &Error)
	{
		Pole.error = Error.what();
		return false;
	}
}

// the model has a text: no value of it is other than finite (ModelName() and the file are made of the text)
bool finiteText(BuiltPole &Pole)
{
	try
	{
		static_cast<void>(Pole.model.Text(glm::dvec3{0.0}));
		return true;
	}
	catch (std::invalid_argument const &Error)
	{
		Pole.error = Error.what();
		return false;
	}
}

// a word of a name of a file: in lower case, a decimal comma 'p', anything else not a letter or a digit '-'
std::string fileWord(std::string_view Text)
{
	std::string word;
	for (auto const letter : Text)
	{
		if (std::isalnum(static_cast<unsigned char>(letter)) != 0)
		{
			word += static_cast<char>(std::tolower(static_cast<unsigned char>(letter)));
			continue;
		}
		word += letter == ',' ? 'p' : '-';
	}
	return word;
}

// a 64-bit FNV-1a hash of the text, folded to 32 bits
std::uint32_t hashOf(std::string_view Text)
{
	std::uint64_t hash{14695981039346656037ULL};
	for (auto const letter : Text)
	{
		hash ^= static_cast<unsigned char>(letter);
		hash *= 1099511628211ULL;
	}
	return static_cast<std::uint32_t>(hash ^ (hash >> 32));
}

// the least distance between the segments P1-Q1 and P2-Q2 (Ericson, Real-Time Collision Detection, 5.1.9)
double segmentDistance(glm::dvec3 const &P1, glm::dvec3 const &Q1, glm::dvec3 const &P2, glm::dvec3 const &Q2)
{
	auto const d1{Q1 - P1};
	auto const d2{Q2 - P2};
	auto const r{P1 - P2};
	auto const a{glm::dot(d1, d1)};
	auto const e{glm::dot(d2, d2)};
	auto const f{glm::dot(d2, r)};
	double constexpr tiny{1e-12};
	double s{0.0};
	double t{0.0};
	if (a <= tiny && e <= tiny)
	{
		return glm::length(r);
	}
	if (a <= tiny)
	{
		t = std::clamp(f / e, 0.0, 1.0);
	}
	else if (auto const c{glm::dot(d1, r)}; e <= tiny)
	{
		s = std::clamp(-c / a, 0.0, 1.0);
	}
	else
	{
		auto const b{glm::dot(d1, d2)};
		auto const denominator{a * e - b * b};
		s = denominator > tiny ? std::clamp((b * f - c * e) / denominator, 0.0, 1.0) : 0.0;
		t = (b * s + f) / e;
		if (t < 0.0)
		{
			t = 0.0;
			s = std::clamp(-c / a, 0.0, 1.0);
		}
		else if (t > 1.0)
		{
			t = 1.0;
			s = std::clamp((b - c) / a, 0.0, 1.0);
		}
	}
	return glm::distance(P1 + d1 * s, P2 + d2 * t);
}

// what a lamp takes up beside its pole: the axis of its arm as a tube, and the body of its luminaire as a rod along it,
// as round as its width or its height, whichever is more
struct LampVolume
{
	std::vector<glm::dvec3> tube;
	double tubeRadius{0.0};
	glm::dvec3 bodyFrom{0.0};
	glm::dvec3 bodyTo{0.0};
	double bodyRadius{0.0};
};

LampVolume lampVolume(Arm const &Arm, Luminaire const &Lamp, LampSpec const &Spec, glm::dvec3 const &Foot)
{
	auto const heading{radians(Spec.heading)};
	glm::dvec3 const out{std::sin(heading), 0.0, std::cos(heading)};
	LampVolume volume;
	volume.tubeRadius = 0.5 * Arm.tube;
	// the straight part on the head of a pole stands in its socket on the axis, which the arms of a double one share
	for (auto const &point : armAxis(Arm, Foot, out))
	{
		if (glm::length(glm::dvec2{point.x, point.z}) >= volume.tubeRadius)
		{
			volume.tube.push_back(point);
		}
	}
	if (volume.tube.empty())
	{
		volume.tube.push_back(Foot);
	}
	// the body as buildLamp() sets it, turned aside and rolled by no more than a few degrees, which is left out
	glm::dvec3 const upright{0.0, 1.0, 0.0};
	auto const pitch{radians(Arm.tilt + lampTilt(Lamp, Spec).value_or(Lamp.tiltFrom))};
	auto const along{out * std::cos(pitch) + upright * std::sin(pitch)};
	auto const up{glm::cross(along, glm::normalize(glm::cross(upright, out)))};
	auto const &end{volume.tube.back()};
	volume.bodyFrom = end - up * (0.5 * Lamp.height);
	volume.bodyTo = volume.bodyFrom + along * Lamp.length;
	volume.bodyRadius = 0.5 * std::max(Lamp.width, Lamp.height);
	return volume;
}

// the least distance from the polyline to the segment From-To
double polylineDistance(std::vector<glm::dvec3> const &Line, glm::dvec3 const &From, glm::dvec3 const &To)
{
	if (Line.size() == 1)
	{
		return segmentDistance(Line.front(), Line.front(), From, To);
	}
	auto least{std::numeric_limits<double>::max()};
	for (std::size_t i = 1; i < Line.size(); ++i)
	{
		least = std::min(least, segmentDistance(Line[i - 1], Line[i], From, To));
	}
	return least;
}

// the least distance between the two polylines
double polylinesDistance(std::vector<glm::dvec3> const &A, std::vector<glm::dvec3> const &B)
{
	if (B.size() == 1)
	{
		return polylineDistance(A, B.front(), B.front());
	}
	auto least{std::numeric_limits<double>::max()};
	for (std::size_t i = 1; i < B.size(); ++i)
	{
		least = std::min(least, polylineDistance(A, B[i - 1], B[i]));
	}
	return least;
}

// the two lamps run into each other: an arm into an arm, a luminaire into a luminaire or into the arm of the other
bool lampsMeet(LampVolume const &A, LampVolume const &B)
{
	return polylinesDistance(A.tube, B.tube) < A.tubeRadius + B.tubeRadius
	    || segmentDistance(A.bodyFrom, A.bodyTo, B.bodyFrom, B.bodyTo) < A.bodyRadius + B.bodyRadius
	    || polylineDistance(A.tube, B.bodyFrom, B.bodyTo) < A.tubeRadius + B.bodyRadius
	    || polylineDistance(B.tube, A.bodyFrom, A.bodyTo) < B.tubeRadius + A.bodyRadius;
}

} // namespace

PoleSpec Normalized(PoleSpec const &Spec)
{
	auto spec{Spec};
	if (spec.depth.has_value())
	{
		spec.depth = std::round(*spec.depth * 100.0) / 100.0;
	}
	// only an assembly has poles to turn under its fittings
	spec.legs = spec.family == PoleFamily::assembly ? wholeTurn(spec.legs) : 0.0;
	for (auto &lamp : spec.lamps)
	{
		lamp.heading = wholeTurn(lamp.heading);
		if (lamp.tilt.has_value())
		{
			lamp.tilt = wholeDegrees(*lamp.tilt);
		}
		lamp.roll = wholeDegrees(lamp.roll);
		lamp.turn = wholeDegrees(lamp.turn);
	}
	return spec;
}

double AssemblyHeight(PoleAssembly const &Assembly, ZnPole const &Of, double const Depth)
{
	return Of.length * std::cos(radians(Assembly.splay)) - Depth;
}

double LegsToward(AssemblyLayout const Layout, double const Yaw, double const PullX, double const PullZ)
{
	if (Layout == AssemblyLayout::twin || std::hypot(PullX, PullZ) < noPull)
	{
		return 0.0;
	}
	// the turn laying x along the pull; the strut of a tripod stands towards -z, a quarter further
	auto const toward{std::atan2(-PullZ, PullX) * 180.0 / std::numbers::pi};
	auto const turn{wholeTurn(toward - Yaw - (Layout == AssemblyLayout::tripod ? 90.0 : 0.0))};
	// a splayed pole turned half round is the same pole
	return Layout == AssemblyLayout::splayed && turn >= 180.0 ? turn - 180.0 : turn;
}

BuiltPole BuildPole(Catalog const &Catalogue, PoleSpec const &Asked, ModelThere const &LampModels)
{
	auto const spec{Normalized(Asked)};
	BuiltPole pole;
	auto const profile{profileOf(Catalogue, spec)};
	if (false == profile.has_value())
	{
		pole.error = std::format("the pole {} isn't in the catalogue", spec.code);
		return pole;
	}
	auto const *const flange{flangePole(Catalogue, spec)};
	// the depth to the centimetre (Normalized): anything from a centimetre on puts the pole in the ground
	if (flange != nullptr && std::abs(spec.depth.value_or(0.0)) >= 0.005)
	{
		pole.error = std::format("the pole {} stands on a flange: it isn't set in the ground", spec.code);
		return pole;
	}
	auto const depth{spec.depth.has_value() ? spec.depth : defaultDepth(Catalogue, spec)};
	if (false == depth.has_value() || (flange == nullptr && *depth <= 0.0) || *depth >= profile->Length())
	{
		pole.error = std::format("how deep the pole {} is set isn't known", spec.code);
		return pole;
	}
	pole.depth = *depth;
	auto const *const assembly{spec.family == PoleFamily::assembly ? Catalogue.FindAssembly(spec.code) : nullptr};
	pole.height = assembly != nullptr ? AssemblyHeight(*assembly, *Catalogue.FindZn(assembly->of), *depth) : HeightAboveGround(*profile, *depth);
	Structure const structure{*profile, assembly != nullptr ? assemblyShafts(*assembly, *profile, *depth, pole.height, spec.legs) : std::vector{uprightShaft(*depth)}};
	if (structure.shafts.empty())
	{
		pole.error = std::format("the strut of the pole {} is too short to reach it", spec.code);
		return pole;
	}
	t3d::Builder const shaftBuilder{pole.model.Mesh("pole", {}, spec.material, shaftColour(Catalogue, spec)), 2.0};
	for (auto const &shaft : structure.shafts)
	{
		buildShaft(shaftBuilder, *profile, shaft);
	}
	if (assembly != nullptr)
	{
		buildTies(pole.model, *assembly, structure, pole.height);
	}
	if (flange != nullptr)
	{
		buildFlange(pole.model, *flange);
	}
	auto built{true};
	if (spec.fitting == Fitting::clamp)
	{
		built = buildClamp(pole.model, Catalogue, spec.fittingCode, structure, pole);
	}
	else if (spec.fitting == Fitting::crossarm)
	{
		built = buildCrossarm(pole.model, Catalogue, spec.fittingCode, pole);
	}
	built = built && lampsBuilt(Catalogue, spec, structure, pole, LampModels) && clearOfGround(Catalogue, spec, pole) && finiteText(pole);
	if (false == built)
	{
		pole.model = t3d::Model{};
		pole.attachments.clear();
		pole.feet.clear();
	}
	return pole;
}

std::optional<std::pair<std::size_t, std::size_t>> LampsClash(Catalog const &Catalogue, PoleSpec const &Spec, BuiltPole const &Pole)
{
	auto const spec{Normalized(Spec)};
	if (spec.lamps.size() != Pole.feet.size())
	{
		return std::nullopt;
	}
	std::vector<LampVolume> volumes;
	for (std::size_t i = 0; i < spec.lamps.size(); ++i)
	{
		auto const &lamp{spec.lamps[i]};
		auto const *arm{Catalogue.FindArm(lamp.arm)};
		auto const *luminaire{Catalogue.FindLuminaire(lamp.luminaire)};
		if (arm == nullptr || luminaire == nullptr)
		{
			return std::nullopt;
		}
		volumes.push_back(lampVolume(*arm, *luminaire, lamp, Pole.feet[i]));
	}
	for (std::size_t i = 0; i < volumes.size(); ++i)
	{
		for (std::size_t j = i + 1; j < volumes.size(); ++j)
		{
			if (lampsMeet(volumes[i], volumes[j]))
			{
				return std::pair{i, j};
			}
		}
	}
	return std::nullopt;
}

std::string ModelName(PoleSpec const &Spec, BuiltPole const &Pole)
{
	auto const spec{Normalized(Spec)};
	std::string name{fileWord(spec.code)};
	name += spec.fitting == Fitting::none ? std::string{"_bez-osprzetu"} : "_" + fileWord(spec.fittingCode);
	// the lamps as groups of the same arm and luminaire, in the order they first come
	std::vector<std::pair<std::string, int>> groups;
	for (auto const &lamp : spec.lamps)
	{
		auto const kind{fileWord(lamp.arm) + "-" + fileWord(lamp.luminaire)};
		if (auto const found{std::ranges::find(groups, kind, &std::pair<std::string, int>::first)}; found != groups.end())
		{
			++found->second;
			continue;
		}
		groups.emplace_back(kind, 1);
	}
	for (auto const &[kind, count] : groups)
	{
		name += std::format("_{}x-{}", count, kind);
	}
	if (groups.empty())
	{
		name += "_bez-opraw";
	}
	return std::format("{}_d{}_{:08x}.t3d", name, std::lround(Pole.depth * 100.0), hashOf(Pole.model.Text(glm::dvec3{0.0})));
}

glm::dmat4 PoleTurn(double const Yaw, glm::dvec2 const &Lean)
{
	// in the order TAnimModel::rotation_scale() turns the instance: round y, then x, then z
	auto turn{glm::rotate(glm::dmat4{1.0}, radians(Yaw), glm::dvec3{0.0, 1.0, 0.0})};
	if (Lean.x != 0.0)
	{
		turn = glm::rotate(turn, radians(Lean.x), glm::dvec3{1.0, 0.0, 0.0});
	}
	if (Lean.y != 0.0)
	{
		turn = glm::rotate(turn, radians(Lean.y), glm::dvec3{0.0, 0.0, 1.0});
	}
	return turn;
}

std::optional<glm::dvec3> NearestFixing(std::vector<glm::dvec3> const &Fixings, glm::dvec3 const &Foot, double const Yaw, glm::dvec3 const &Point, glm::dvec2 const &Lean)
{
	auto const turn{PoleTurn(Yaw, Lean)};
	std::optional<glm::dvec3> nearest;
	for (auto const &fixing : Fixings)
	{
		glm::dvec3 const placed{Foot + glm::dvec3{turn * glm::dvec4{fixing, 1.0}}};
		if (false == nearest.has_value() || glm::distance(placed, Point) < glm::distance(*nearest, Point))
		{
			nearest = placed;
		}
	}
	return nearest;
}

glm::dvec3 ColourOf(double const Kelvin)
{
	// the fit of the colours of the black body by Tanner Helland, good between 1000 and 40000 K
	auto const t{std::clamp(Kelvin, 1000.0, 40000.0) / 100.0};
	double red{255.0};
	double green{0.0};
	double blue{255.0};
	if (t > 66.0)
	{
		red = 329.698727446 * std::pow(t - 60.0, -0.1332047592);
		green = 288.1221695283 * std::pow(t - 60.0, -0.0755148492);
	}
	else
	{
		green = 99.4708025861 * std::log(t) - 161.1195681661;
		blue = (t <= 19.0 ? 0.0 : 138.5177312231 * std::log(t - 10.0) - 305.0447927307);
	}
	return glm::clamp(glm::dvec3{red, green, blue}, glm::dvec3{0.0}, glm::dvec3{255.0});
}

Cone ConeOf(Luminaire const &Lamp)
{
	auto const falloff{Lamp.beamWide.value_or(defaultFalloff)};
	return {falloff, 0.5 * falloff};
}

double HotspotPowerOf(Luminaire const &Lamp, double const ReferenceIntensity)
{
	if (ReferenceIntensity <= 0.0)
	{
		return 100.0;
	}
	// the flux the luminaire gives out: a lamp's less what the luminaire keeps, where its sheet says how much
	auto const flux{Lamp.fluxKind == FluxKind::lamp ? Lamp.flux * Lamp.lor.value_or(1.0) : Lamp.flux};
	// spread evenly over the cone: its solid angle 2 pi (1 - cos of its half), above 0 for a beam above 0 (the catalogue's)
	auto const solidAngle{2.0 * std::numbers::pi * (1.0 - std::cos(radians(0.5 * ConeOf(Lamp).falloff)))};
	return 100.0 * flux / solidAngle / ReferenceIntensity;
}

} // namespace powerline
