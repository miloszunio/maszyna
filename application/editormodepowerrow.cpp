/*
This Source Code Form is subject to the
terms of the Mozilla Public License, v.
2.0. If a copy of the MPL was not
distributed with this file, You can
obtain one at
http://mozilla.org/MPL/2.0/.
*/


// the row of poles of the power lines (power_editor, application/editormodepower.h): the poles of the options put down evenly
// along a road, outside its pavement, or along a line drawn over the ground, such as a fence

#include "stdafx.h"
#include "application/editormodepower.h"
#include "application/editormodeshared.h"
#include "application/editorprojection.h"
#include "editor/editorFormat.hpp"
#include "simulation/simulation.h"
#include "utilities/Globals.h"
#include "utilities/Logs.h"
#include "utilities/translation.h"
#include "world/powerline_pole.h"
#include "world/powerline_row.h"
#include "world/Road.h"
#include "imgui/imgui.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <deque>
#include <iterator>
#include <limits>

namespace
{

// m: ends of the pieces of a road this close are the same point, as in the profile of the road
double constexpr kJoin{0.5};
// m: how far from the edge of a road the cursor still takes it
double constexpr kNearRoad{5.0};
// m: how far apart the points a road is followed by are
double constexpr kRoadStep{2.0};
// m: the most of a road followed each way from where it's clicked
double constexpr kLongestRun{5000.0};
// m, how high the poles of the preview are drawn
double constexpr kPreviewPole{4.0};
// m, the least a lighting pole stands from the roadway (WR-D-72-1, table 4.7.1.1): from the face of a kerb on the streets of
// the classes G, Z, L and D, and from the edge of a roadway without one
double constexpr kFromKerb{0.5};
double constexpr kFromEdge{1.0};

double flat_distance(glm::dvec3 const &A, glm::dvec3 const &B)
{
	return std::hypot(A.x - B.x, A.z - B.z);
}

bool shown(road_node const *Road)
{
	return Road != nullptr && false == Road->m_editorremoved;
}

// a piece of a road with the way it's followed
struct road_piece
{
	road_node const *road{nullptr};
	bool reversed{false};
};

glm::dvec3 end_of(road_piece const &Piece, bool const Far)
{
	return Piece.road->definition().point(Far == Piece.reversed ? 0.0 : 1.0);
}

// the only other piece which goes on from the far end of the Piece; none at an end, a junction or a fork
std::optional<road_piece> piece_after(road_piece const &Piece)
{
	auto const end{end_of(Piece, true)};
	std::optional<road_piece> found;
	for (auto const *road : simulation::Roads.sequence())
	{
		if (false == shown(road) || road == Piece.road)
			continue;
		for (auto const reversed : {false, true})
		{
			road_piece const next{road, reversed};
			if (glm::distance(end_of(next, false), end) >= kJoin)
				continue;
			if (found.has_value())
				return std::nullopt;
			found = next;
		}
	}
	return found;
}

// the pieces of the road in a row, through the Piece: from an end, a junction or a fork to the next one
std::deque<road_piece> pieces_through(road_node const *Road)
{
	std::deque<road_piece> pieces{{Road, false}};
	auto const taken = [&pieces](road_node const *Next) { return std::ranges::find(pieces, Next, &road_piece::road) != pieces.end(); };
	double length{0.0};
	for (auto next{piece_after(pieces.back())}; next.has_value() && false == taken(next->road) && length < kLongestRun; next = piece_after(pieces.back()))
	{
		pieces.push_back(*next);
		length += next->road->definition().length();
	}
	length = 0.0;
	auto const back = [&pieces]() { return piece_after({pieces.front().road, false == pieces.front().reversed}); };
	for (auto next{back()}; next.has_value() && false == taken(next->road) && length < kLongestRun; next = back())
	{
		pieces.push_front({next->road, false == next->reversed});
		length += next->road->definition().length();
	}
	return pieces;
}

powerline::RoadPoint point_of(road_node::state const &Road, double const T, bool const Reversed)
{
	std::array<powerline::RoadSide, 2> sides;
	for (std::size_t side = 0; side < 2; ++side)
	{
		auto const &data{Road.sides[side]};
		auto const lined{data.type != road_node::side_type::none && data.width > 0.f};
		sides[side].width = (Road.kerbs[side] ? static_cast<double>(Road.kerbwidth) : 0.0) + (lined ? static_cast<double>(data.width) : 0.0);
		sides[side].kerbed = Road.kerbs[side] || (lined && data.type == road_node::side_type::sidewalk);
	}
	return powerline::RoadPointOf(Road.point(T), Road.tangent(T), 0.5 * Road.span(T), sides, Reversed);
}

std::vector<powerline::RoadPoint> points_through(road_node const *Road)
{
	std::vector<powerline::RoadPoint> points;
	for (auto const &[road, reversed] : pieces_through(Road))
	{
		auto const &state{road->definition()};
		auto const steps{std::max(1, static_cast<int>(std::ceil(state.length() / kRoadStep)))};
		for (int step = 0; step <= steps; ++step)
		{
			auto const t{static_cast<double>(step) / steps};
			points.push_back(point_of(state, reversed ? 1.0 - t : t, reversed));
		}
	}
	return points;
}

// the road whose surface, or what lines it, is under the Point or nearest to it within kNearRoad
road_node const *road_near(glm::dvec3 const &Point)
{
	road_node const *found{nullptr};
	auto best{kNearRoad};
	for (auto const *road : simulation::Roads.sequence())
	{
		if (false == shown(road))
			continue;
		auto const &state{road->definition()};
		// a curve goes no further from its start than the lines its ends and its handles make, which are quicker to measure
		auto const &axis{state.axis.points};
		using enum segment_data::point;
		auto const furthest{glm::distance(axis[start], axis[end]) + 2.0 * (glm::length(axis[control1]) + glm::length(axis[control2]))};
		if (flat_distance(axis[start], Point) > furthest + kNearRoad + state.span(0.0) + state.span(1.0) + state.sides[0].width + state.sides[1].width)
			continue;
		std::vector<powerline::RoadPoint> points;
		auto const steps{std::max(1, static_cast<int>(std::ceil(state.length() / (4.0 * kRoadStep))))};
		for (int step = 0; step <= steps; ++step)
			points.push_back(point_of(state, static_cast<double>(step) / steps, false));
		if (auto const spot{powerline::SpotBy(points, Point)}; spot.past < best)
		{
			best = spot.past;
			found = road;
		}
	}
	return found;
}

} // namespace

void power_editor::drop_row()
{
	m_row.points.clear();
	m_row.road.clear();
}

power_editor::row_plan power_editor::planned_row(glm::dvec3 const &Cursor) const
{
	row_plan plan;
	auto const &row{m_row};
	powerline::RowSettings settings{.spacing = row.spacing, .offset = row.offset, .start = row.start, .left = row.left};
	if (row.points.empty())
		return plan;
	if (row.by_road)
	{
		auto const from{powerline::SpotBy(row.road, row.points.front())};
		auto const to{powerline::SpotBy(row.road, Cursor)};
		// the side of the road the first click is on; followed back, its left is the right of the row
		auto const left{from.aside >= 0.0};
		auto edge{powerline::EdgeBetween(row.road, from.along, to.along, left)};
		plan.line = std::move(edge.line);
		plan.from_roadway = edge.beside.width + settings.offset;
		plan.least = edge.beside.kerbed ? kFromKerb : kFromEdge;
		settings.left = left == (to.along >= from.along);
	}
	else
	{
		plan.line = row.points;
		plan.line.push_back(Cursor);
	}
	plan.places = powerline::RowAlong(plan.line, settings);
	return plan;
}

void power_editor::row_click(glm::dvec3 const &Point)
{
	if (false == m_row.by_road)
	{
		m_row.points.push_back(Point);
		status(STR("The line of the row: LMB adds a point, Enter puts the poles down, Esc drops the line"));
		return;
	}
	auto const *road{road_near(Point)};
	if (road == nullptr)
	{
		status(STR("Click a road: the poles stand along its edge, on the side clicked. For a fence or a path without a road turn \"Along a road\" off"), true);
		return;
	}
	if (m_row.points.empty())
	{
		m_row.points.push_back(Point);
		// the road is followed once: it isn't edited while the row is laid
		m_row.road = points_through(road);
		status(STR("The row starts here: click the same road where it ends"));
		return;
	}
	if (powerline::SpotBy(m_row.road, Point).past >= kNearRoad)
	{
		status(STR("This is another road, or past a junction: click the road the row starts by"), true);
		return;
	}
	lay_row(planned_row(Point));
}

bool power_editor::finish_row()
{
	if (m_row.points.empty() || m_row.by_road)
		return false;
	// the line ends at its last point, not at the cursor
	auto const last{m_row.points.back()};
	lay_row(planned_row(last));
	return true;
}

void power_editor::lay_row(row_plan const &Plan)
{
	check_choice();
	auto const spec{chosen_spec()};
	if (false == spec.has_value() || false == m_problem.empty())
	{
		status(format(STR_C("This pole can't be made: %s"), m_problem.c_str()), true);
		return;
	}
	if (Plan.places.empty())
	{
		status(STR("The row is shorter than its start: nothing to put down"), true);
		return;
	}
	if (Plan.places.size() > powerline::MostRowPoles)
	{
		status(format(STR_C("The row would have more than %d poles: a wider spacing or a shorter row is needed"), static_cast<int>(powerline::MostRowPoles)), true);
		return;
	}
	std::vector<glm::dvec3> feet;
	for (auto const &place : Plan.places)
		feet.push_back(place.foot);
	std::vector<char> found;
	auto const ground{std::as_const(e).ground_heights(feet, true, &found)};
	++m_group;
	for (std::size_t index = 0; index < feet.size(); ++index)
	{
		powerline::PoleEntry entry;
		entry.position = feet[index];
		// where there is no ground under it, the pole stands as high as the line
		if (found[index] != 0 && std::isfinite(ground[index]))
			entry.position.y = ground[index];
		entry.spec = *spec;
		entry.yaw = Plan.places[index].yaw;
		entry.lean = m_next_lean;
		auto const *pole{create_pole(entry)};
		draw_lean();
		if (pole->Model() == nullptr)
		{
			drop_row();
			status(STR("The model of the pole can't be made, see the log"), true);
			return;
		}
	}
	drop_row();
	auto text{format(STR_C("Row of %d poles put down, %.1f m apart; Ctrl+Z takes the whole row back"), static_cast<int>(feet.size()), static_cast<double>(m_row.spacing))};
	auto const near{Plan.from_roadway.has_value() && *Plan.from_roadway < Plan.least};
	if (near)
		text += ". " + near_roadway(Plan);
	status(text, near);
}

std::string power_editor::near_roadway(row_plan const &Plan)
{
	return format(STR_C("The poles stand %.2f m from the roadway, at least %.1f m is needed there (WR-D-72-1)"), Plan.from_roadway.value_or(0.0), Plan.least);
}

void power_editor::draw_row(ImDrawList *Drawlist, screen_projection const &Projection, float const Scale) const
{
	auto const cursor{std::as_const(e).cursor_ground()};
	if (m_row.points.empty())
	{
		// whether a click would take a road
		if (m_row.by_road)
			Projection.line(Drawlist, cursor, cursor + glm::dvec3{0.0, kPreviewPole, 0.0}, road_near(cursor) != nullptr ? overlay_color::grip : overlay_color::invalid, 2.0f * Scale);
		return;
	}
	auto const plan{planned_row(cursor)};
	auto const near{plan.from_roadway.has_value() && *plan.from_roadway < plan.least};
	auto const colour{m_problem.empty() && false == near && plan.places.size() <= powerline::MostRowPoles ? overlay_color::grip : overlay_color::invalid};
	for (std::size_t index = 1; index < plan.line.size(); ++index)
		Projection.line(Drawlist, plan.line[index - 1], plan.line[index], overlay_color::highlight, 1.5f * Scale);
	for (auto const &place : plan.places)
	{
		Projection.line(Drawlist, place.foot, place.foot + glm::dvec3{0.0, kPreviewPole, 0.0}, colour, 2.0f * Scale);
		if (ImVec2 point; Projection.project(place.foot, point))
			Drawlist->AddCircleFilled(point, 3.0f * Scale, colour);
	}
}

void power_editor::render_row_options()
{
	ImGui::SeparatorText(STR_C("nN: the row of poles"));
	if (begin_fields("##powerrow", 0.40f))
	{
		field_row("Along a road##powerrowroad");
		if (ImGui::Checkbox("##powerrowroad", &m_row.by_road))
			drop_row();
		item_tooltip("The row follows the edge of a road, outside its shoulder or pavement: LMB where it starts, on the side of the road the poles stand on, and LMB where it ends. Otherwise LMB draws the line, such as a fence, and Enter puts the poles down");
		auto const length = [](char const *Id, float &Value, float const Step, float const Least, float const Most) {
			auto const before{Value};
			ImGui::DragFloat(Id, &Value, Step, Least, Most, "%.2f", ImGuiSliderFlags_AlwaysClamp);
			// a value typed in can be nan, which the clamp lets through
			if (false == std::isfinite(Value))
				Value = before;
		};
		field_row("Spacing (m)##powerrowspacing");
		length("##powerrowspacing", m_row.spacing, 0.5f, 1.0f, 200.0f);
		item_tooltip("How far apart the poles are, along the row");
		field_row("Offset (m)##powerrowoffset");
		length("##powerrowoffset", m_row.offset, 0.05f, 0.0f, 20.0f);
		item_tooltip("How far the poles stand from the line, or from the outer edge of the road with its shoulder or pavement");
		field_row("First pole (m)##powerrowstart");
		length("##powerrowstart", m_row.start, 0.5f, 0.0f, 200.0f);
		item_tooltip("How far from the start of the row the first pole stands");
		if (false == m_row.by_road)
		{
			field_row("On the left##powerrowleft");
			ImGui::Checkbox("##powerrowleft", &m_row.left);
			item_tooltip("The poles stand on the left of the line, looking the way it's drawn; otherwise on its right. Their arms reach out over the line");
		}
		ImGui::EndTable();
	}
}

void power_editor::choose_row_pole()
{
	// the first time the row is taken with a pole of a line in the options, a lamp for a pavement comes instead of it
	auto const family{static_cast<powerline::PoleFamily>(m_choice.family)};
	if (m_row.taken || family == powerline::PoleFamily::steel || family == powerline::PoleFamily::lighting)
		return;
	m_row.taken = true;
	auto const &catalogue{PowerlineCatalogue()};
	auto const place = [](auto const &List, std::string_view const Code, int &Into) {
		auto const found{std::ranges::find_if(List, [Code](auto const &One) { return One.info.code == Code; })};
		if (found != List.end())
			Into = static_cast<int>(std::distance(List.begin(), found));
	};
	if (catalogue.FindSteel("SAL-4/B60") == nullptr)
		return;
	m_choice.family = static_cast<int>(powerline::PoleFamily::steel);
	m_choice.fitting = static_cast<int>(powerline::Fitting::none);
	m_choice.lamp = true;
	place(catalogue.SteelPoles(), "SAL-4/B60", m_choice.code);
	place(catalogue.Arms(), "W1-50/5", m_choice.arm);
	place(catalogue.Luminaires(), "ISKRA-LED24", m_choice.luminaire);
}

void power_editor::selftest_row(std::istringstream &Words)
{
	// road|line, the spacing, the offset, then the points (x z) the row is clicked through
	std::string kind;
	Words >> kind >> m_row.spacing >> m_row.offset;
	choose_page(page::low);
	choose_tool(tool::row);
	m_row.by_road = kind == "road";
	drop_row();
	auto const before{simulation::PowerPoles.sequence().size()};
	glm::dvec3 point{0.0};
	while (Words >> point.x >> point.z)
	{
		std::vector<char> found;
		point.y = Global.pCamera.Pos.y;
		if (auto const height{std::as_const(e).ground_heights({point}, true, &found).front()}; found.front() != 0)
			point.y = height;
		row_click(point);
	}
	finish_row();
	WriteLog(format("SELFTEST powerrow %s: %zu poles", kind.c_str(), simulation::PowerPoles.sequence().size() - before));
}
