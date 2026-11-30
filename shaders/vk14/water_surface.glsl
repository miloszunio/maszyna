// the water of the scenery as gfx.water.realistic draws it (gl::scene_ubs::env_params.w), for mat_water.frag and
// mat_water_specgloss.frag; shaders/ogl46/water_surface.glsl with the reflection of the scene of the vulkan renderer, which takes
// its weight for the ray tracing. included after light_common.glsl, apply_fog.glsl and tonemapping.glsl, with the textures of the
// material (normalmap, dudvmap, diffuse) and the outputs (out_color, out_motion) declared before.
// the surface is a mirror rippled by three layers of the normal map going different ways at different scales (the dudv map bends
// them, so they don't slide along as rigid sheets), reflecting the scene where the screen space reflections (or the ray tracing)
// find it and the sky elsewhere, with the fresnel of water. under it the water lets the bottom through, less the deeper it goes,
// and gives back the light it scatters in the colour of the material: how deep it is comes from the depth of the opaque scene
// drawn before the colour (scene_depth), where the frame has it, and the surface fades out where it meets the ground, so the
// shore has no hard edge. without that depth the water is as clear as the alpha of its colour says, as the old water was.
// the material: param_color rgb the colour of the water, a how murky it is (0 clear .. 1 one sees half a metre into it);
// param_wave_strength how steep the ripples are (0.05 as shipped) and how much the dudv map bends them, param_wave_speed how
// fast they go (texture coordinates per second); param_reflection the share of the reflection of the surroundings, param_specular
// the highlights of the sun and the lamps (1 and more: all of them), param_glossiness the exponent of the old highlight, which
// sets how smooth the surface is between the ripples

#ifndef WATER_SURFACE_GLSL
#define WATER_SURFACE_GLSL

// the specular level of water (light_common.glsl: 0.08 times it at normal incidence, 2%)
const float WATER_SPECULARITY = 0.25;
// how far one sees into the clearest and the murkiest water, metres
const float WATER_CLEAR_VISIBILITY = 12.0;
const float WATER_MURKY_VISIBILITY = 0.5;
// the depth at which the surface fades in from the shore, metres, and how much it grows with the distance from the camera
const float WATER_SHORE_FADE = 0.1;
const float WATER_SHORE_FADE_DISTANCE = 0.002;

// the water drawn as realistic (gfx.water.realistic)
bool water_realistic()
{
	return env_params.w > 0.5;
}

// the roughness of the surface between the ripples, from the exponent of the old highlight; not below the one which keeps the
// highlight of the sun from getting so small and bright that the blending divides it out of range
float water_roughness()
{
	return clamp(phong_roughness(abs(param[1].w)) * 0.5, 0.06, 1.0);
}

// how much the dudv map shifts the coordinates of the material, slowly moving
vec2 water_flow(vec2 uv)
{
	vec2 moving = fract(vec2(0.31, 0.17) * (param[2].z * time));
	return (texture(dudvmap, uv * 0.5 + moving).rg * 2.0 - 1.0) * (param[2].y * 0.6);
}

// a texel of the normal map as a slope in the space of the tangents (x / z, y / z)
vec2 water_slope(vec2 uv)
{
	vec2 xy = texture(normalmap, uv).rg * 2.0 - 1.0;
	float z = sqrt(1.0 - clamp(dot(xy, xy), 0.0, 1.0));
	return xy / max(z, 0.2);
}

// the normal of the ripples in the space of the tangents at the coordinates Uv of the material shifted by Flow, Distance metres
// from the camera: three layers of the normal map at different scales going different ways, the second turned by 60 degrees so
// the tilings don't line up. the slopes add up; far away they're flattened, where the normal map would only shimmer
vec3 water_wave_normal(vec2 uv, vec2 flow, float distance)
{
	float speed = param[2].z;
	float strength = clamp(param[2].y / 0.05, 0.0, 4.0) * mix(1.0, 0.4, smoothstep(40.0, 600.0, distance));
	// the rotation by 60 degrees, and back for the slopes read through it
	mat2 turn = mat2(0.5, 0.866025, -0.866025, 0.5);
	vec2 a = uv + flow + fract(vec2(1.0, 0.35) * (speed * time));
	vec2 b = turn * (uv * 2.37 - flow * 1.7) + fract(vec2(-0.45, 1.0) * (speed * 1.31 * time));
	vec2 c = uv * 0.23 + fract(vec2(0.2, -0.6) * (speed * 0.5 * time));
	vec2 slope = water_slope(a) + transpose(turn) * water_slope(b) * 0.7 + water_slope(c) * 0.6;
	return normalize(vec3(slope * (strength * 0.6), 1.0));
}

// the water between the surface and what is behind it in the depth of the opaque scene drawn before the colour, metres: x along
// the ray of the view, y straight down (from the angle the view meets the surface at). negative where it isn't known: the frame
// has no such depth (it's there with the contact shadows, the screen space reflections or the ambient occlusion in the light of
// the surfaces, only in the colour pass of the main view), or it doesn't hold what is behind the surface
vec2 water_thickness(vec3 geonormal)
{
	if ((contact_shadow_params.x <= 0.0) && (ssr_params.x <= 0.0) && (ao_params.x <= 0.0))
		return vec2(-1.0);
	// the perspective with the far plane at infinity and the reverse z, a depth d is a surface n / d away along the axis of the view
	float near = projection[3][2];
	if (near <= 0.0)
		return vec2(-1.0);
	ivec2 size = textureSize(scene_depth, 0);
	float depth = texelFetch(scene_depth, clamp(ivec2(gl_FragCoord.xy), ivec2(0), size - 1), 0).r;
	float surface = max(-f_pos.z, 1e-3);
	// nothing behind (the sky, or past what the depth was drawn for): as deep as it gets
	if (depth <= 0.0)
		return vec2(1.0e4);
	float along = near / depth - surface;
	if (along < -0.25)
		return vec2(-1.0);
	float ray = max(along, 0.0) * length(f_pos.xyz) / surface;
	return vec2(ray, ray * abs(dot(normalize(f_pos.xyz), geonormal)));
}

// the light falling on the water from above which the water scatters back: the ambient light of the sky, the sun (where its
// shadow and the clouds let it) and the lamps (Lampdiffuse), on a surface facing Geonormal
vec3 water_light(vec3 geonormal, vec2 skyoccl, float shadow, float cloudsun, vec3 lampdiffuse)
{
	vec3 light = add_sky_ambient(ambient, geonormal) * (AMBIENT_SCALE * skyoccl.x);
	if (lights_count > 0U)
	{
		vec3 light_dir = normalize(-lights[0].dir);
		float NdotL = max(dot(geonormal, light_dir), 0.0);
		vec3 sunlight = lights[0].color * (SUN_DIFFUSE_SCALE * lights[0].intensity * cloudsun * skyoccl.y);
		light += sunlight * (NdotL * (1.0 - (1.0 - shadow_tone) * shadow));
	}
	return light + lampdiffuse;
}

// the colour of the water the light scattered in it takes: the colour of the material with the detail of its texture (the texel
// against the average of the texture, its last mipmap)
vec3 water_colour(vec2 coords)
{
	vec3 texel = texture(diffuse, coords).rgb;
	vec3 average = textureLod(diffuse, coords, 16.0).rgb;
	vec3 detail = clamp(texel / max(average, vec3(1e-3)), 0.0, 3.0);
	return pow(max(param[0].rgb, vec3(0.0)), vec3(2.2)) * mix(vec3(1.0), detail, 0.5);
}

// how much of the light the water lets through over a metre, for each channel: the murkier the water, the more; the channels its
// colour is strong in less, so what is seen through it takes the colour of the water the deeper it lies
vec3 water_absorption(vec3 colour)
{
	float visibility = mix(WATER_CLEAR_VISIBILITY, WATER_MURKY_VISIBILITY, clamp(param[0].a, 0.0, 1.0));
	vec3 tint = colour / max(max(colour.r, max(colour.g, colour.b)), 1e-4);
	return (3.0 / visibility) * (vec3(1.0) - 0.75 * tint);
}

// the reflection of the surroundings in the rippled surface: the scene where the screen space reflections (or the ray tracing)
// find it, the sky and the ground of the environment map elsewhere. Weight: how much of it is seen
vec3 water_reflection(vec3 fragnormal, float roughness, float weight, float skylight)
{
	vec3 surroundings = reflection_surroundings(fragnormal, roughness) * skylight;
	vec4 scene = vec4(0.0);
	if (((ssr_params.x > 0.0) || (ssr_params2.z > 0.0)) && (weight > REFLECTION_SCENE_WEIGHT))
		scene = reflection_scene(fragnormal, roughness, weight);
	return scene.rgb + surroundings * (1.0 - scene.a);
}

// the ice on the water (environment/waterice.h, gfx.water.ice; gl::weather_ubs::water_ice, water_slush and water_fall): the
// weather keeps how thick it is on still, slowly flowing and fast flowing water, the material says which of them it is
// (param_water_kind: 1 still, 2 slowly flowing, 3 fast flowing, a negative one never freezes; left out, 0, it's taken as slowly
// flowing, so a river isn't frozen over by the first light frost as a pond is). where the ice lies is worked out here, at each
// fragment: the shallows by the shore freeze first, the current keeps the middle of a river open the longest and fast water keeps
// only the ice at its banks (by the depth of the water, where the frame has it), nothing freezes on the slope of a weir. the first
// ice is clear and dark, a still mirror the bottom is seen through; as it thickens it whitens and hides the water; the snow lies
// on it from a centimetre on, swept into lanes by a wind, and a thaw leaves water standing on it. before the cover the slush of a
// frost and of the snow falling into water at zero dulls the ripples in patches.
// the patterns are laid out in metres of the world, not in the coordinates of the material, whose scale differs from one body of
// water to another. gfx.water.ice simple leaves out the noise, the slush, the snow and the meltwater: an even sheet from the shores

// the albedo of white ice, of the snow lying on it and of the slush
const vec3 WATER_ICE_WHITE = vec3(0.60, 0.68, 0.72);
const vec3 WATER_ICE_SNOW = vec3(0.86, 0.87, 0.88);
const vec3 WATER_ICE_SLUSH = vec3(0.45, 0.50, 0.53);
// m of ice from which the first skin shows and at which it is closed
const float WATER_ICE_FIRST = 0.002;
const float WATER_ICE_CLOSED = 0.012;
// m of ice from which a whole body of still water, and of slowly flowing water, is closed whatever the depth and the noise: the
// thinnest share the ice of a fragment gets of the thickness of its kind (see water_cover()) still closes it
const float WATER_ICE_ALL_STILL = 0.03;
const float WATER_ICE_ALL_SLOW = 0.06;

// what covers the water at a fragment
struct water_cover_s
{
	float ice; // the share of the surface under the ice
	float white; // how white the ice is: 0 clear and dark, 1 white and opaque
	float snow; // the share of the ice under the snow lying on it
	float slush; // the share of the open water under the slush
	float wet; // the water standing on the ice
};

// the kind of the water of the material: 0 still, 1 slowly flowing, 2 fast flowing; -1 one which never freezes
float water_kind()
{
	float kind = param[2].x;
	if (kind < -0.5)
		return -1.0;
	if ((kind > 0.5) && (kind < 1.5))
		return 0.0;
	return (kind > 2.5) ? 2.0 : 1.0;
}

// whether the ice is drawn on the water of the material at all: the same for all of its fragments
bool water_ice_drawn()
{
	return (water_fall.z > 0.5) && (cab_interior < 0.5) && (water_kind() > -0.5);
}

// the water of the material is closed by the ice all over, the same for all of its fragments: no ripples are left to work out
bool water_ice_all()
{
	if (false == water_ice_drawn())
		return false;
	float kind = water_kind();
	if (kind < 0.5)
		return water_ice.x >= WATER_ICE_ALL_STILL;
	return (kind < 1.5) && (water_ice.y >= WATER_ICE_ALL_SLOW);
}

float water_hash(vec2 p)
{
	vec3 q = fract(vec3(p.xyx) * 0.1031);
	q += dot(q, q.yzx + 33.33);
	return fract((q.x + q.y) * q.z);
}

// value noise 0..1 over cells of Cell metres (which divide 64) at Place: world x and z less the whole 64 m of the camera of the
// pass, which are added back by the cells, so the pattern stays where it is in the world as the camera goes
float water_noise(vec2 place, float cell)
{
	vec2 p = place / cell;
	vec2 i = floor(p);
	vec2 f = p - i;
	i += mod(camera_hi.xz / cell, 4096.0);
	vec2 u = f * f * (3.0 - 2.0 * f);
	float a = water_hash(mod(i, 4096.0));
	float b = water_hash(mod(i + vec2(1.0, 0.0), 4096.0));
	float c = water_hash(mod(i + vec2(0.0, 1.0), 4096.0));
	float d = water_hash(mod(i + vec2(1.0, 1.0), 4096.0));
	return mix(mix(a, b, u.x), mix(c, d, u.x), u.y);
}

// the lanes the wind sweeps bare on smooth ice, 0..1: long along the wind, a few metres across it. Place as for water_noise()
float water_ice_swept(vec2 place)
{
	vec2 wind = snow_wind.xy;
	float speed = length(wind);
	if (speed < 3.0)
		return 0.0;
	vec2 along = wind / speed;
	// turned to the wind the cells don't line up with the 64 m of the camera: the place within 4096 m of the world instead, with a
	// seam of the pattern where it wraps
	vec2 whole = place + mod(camera_hi.xz, 4096.0);
	vec2 turned = vec2(dot(whole, vec2(-along.y, along.x)) / 3.0, dot(whole, along) / 24.0);
	vec2 i = floor(turned);
	vec2 f = turned - i;
	vec2 u = f * f * (3.0 - 2.0 * f);
	float lanes = mix(mix(water_hash(i), water_hash(i + vec2(1.0, 0.0)), u.x), mix(water_hash(i + vec2(0.0, 1.0)), water_hash(i + vec2(1.0, 1.0)), u.x), u.y);
	return smoothstep(0.45, 0.75, lanes) * smoothstep(3.0, 9.0, speed);
}

// what covers the water at the fragment. World: its offset from the camera along the world axes, Worldnormal: the normal of the
// surface in the world, Depth: the water under it straight down, m, negative where it isn't known
water_cover_s water_cover(vec3 world, vec3 worldnormal, float depth)
{
	water_cover_s cover = water_cover_s(0.0, 0.0, 0.0, 0.0, 0.0);
	if (false == water_ice_drawn())
		return cover;
	float kind = water_kind();
	float thickness = water_ice.y;
	float slush = water_slush.y;
	if (kind < 0.5)
	{
		thickness = water_ice.x;
		slush = water_slush.x;
	}
	else if (kind > 1.5)
	{
		thickness = water_ice.z;
		slush = water_slush.z;
	}
	if (thickness + slush <= 0.0)
		return cover;
	// level water only: none on the slope of a weir or a cascade
	float level = smoothstep(0.97, 0.995, abs(worldnormal.y));
	if (level <= 0.0)
		return cover;
	bool full = water_fall.z > 1.5;
	vec2 place = world.xz + camera_lo.xz;
	float broad = full ? water_noise(place, 16.0) : 0.5;
	float fine = full ? water_noise(place, 2.0) : 0.5;
	float flowing = step(0.5, kind);
	float fast = step(1.5, kind);
	float local = thickness;
	if (depth >= 0.0)
	{
		float shallow = 1.0 - smoothstep(0.0, 1.5, depth);
		local *= mix(0.8, 1.6, shallow);
		local *= mix(1.0, mix(0.5, 1.0, shallow), flowing);
		local *= mix(1.0, 1.0 - smoothstep(0.2, 0.9, depth), fast);
	}
	else
		local *= mix(1.0, 0.5, fast);
	// broken into sheets rather than ending in an even line
	float grown = local * mix(0.55, 1.45, broad);
	cover.ice = smoothstep(WATER_ICE_FIRST, WATER_ICE_CLOSED, grown) * level;
	cover.white = smoothstep(0.03, 0.12, grown + 0.02 * (fine - 0.5));
	if (false == full)
		return cover;
	// the slush on what is still open, in patches which grow together
	cover.slush = (1.0 - cover.ice) * level * step(0.01, slush) * smoothstep(1.0 - slush, 1.25 - slush, 0.6 * broad + 0.4 * fine);
	// the snow on the ice which bears it: none under a roof or a bridge, less in the lanes the wind sweeps
	float lying = water_ice.w * smoothstep(0.008, 0.02, grown) * (1.0 - sky_occlusion_cover(world + vec3(0.0, 0.05, 0.0)));
	if (lying > 0.0)
		lying *= 1.0 - 0.9 * water_ice_swept(place);
	cover.snow = smoothstep(0.002, 0.02, lying);
	cover.wet = clamp(water_slush.w, 0.0, 1.0);
	return cover;
}

// the roughness of the surface under what covers it: clear ice a mirror, white ice dull, the meltwater smooth again, the snow matt
float water_cover_roughness(float roughness, water_cover_s cover)
{
	float ice = mix(0.07, 0.35, cover.white);
	ice = mix(ice, 0.05, cover.wet * 0.7);
	ice = mix(ice, 0.9, cover.snow);
	roughness = mix(roughness, ice, cover.ice);
	return mix(roughness, max(roughness, 0.55), cover.slush);
}

// the rain and the snow falling on the water (gfx.water.precipitation; gl::weather_ubs::water_fall). the drops and the flakes
// of the air (particles_precipitation.comp) don't know where the water is, so what they leave on it is worked out here, in
// cells of the world which each take a drop or a flake at a time, at a random place and moment: no neighbours are searched.
// a drop leaves a ring which spreads at about a quarter of a metre a second and dies away within a second; in a light rain
// fewer cells take one. far away, where a ring is smaller than a pixel, the surface is rougher instead, so the mirror of the sky
// dulls evenly near and far. a flake leaves no ring: it lies on the water as a white speck and melts, sooner in warm water, in
// seconds in water at zero (water_fall.w, where the slush then comes from). none of it under a roof or a bridge, none on the ice
// but in the meltwater standing on it

// m from the camera to which the rings of the rain are drawn, fading out over the last of them, and the specks of the snow
const float WATER_RINGS_NEAR = 15.0;
const float WATER_RINGS_FAR = 40.0;
const float WATER_FLAKES_NEAR = 4.0;
const float WATER_FLAKES_FAR = 10.0;

// whether what falls is drawn on the water at all: the same for all the fragments
bool water_fall_drawn()
{
	return (water_fall.w > 0.0) && (cab_interior < 0.5) && (water_fall.x + water_fall.y > 0.01);
}

vec3 water_hash3(vec3 p)
{
	p = fract(p * vec3(0.1031, 0.1030, 0.0973));
	p += dot(p, p.yxz + 33.33);
	return fract((p.xxy + p.yxx) * p.zyx);
}

// the cell of the world holding Place (as for water_noise()), of Cell metres (which divide 64): its number, wrapped, and the
// place within it, 0..1
vec2 water_cell_of(vec2 place, float cell, out vec2 within)
{
	vec2 p = place / cell;
	vec2 i = floor(p);
	within = p - i;
	return mod(i + mod(floor(camera_hi.xz / cell + 0.5), 4096.0), 4096.0);
}

// the slope the ring of the drop of a cell leaves at Place, along the world x and z: cells of Cell m, a drop every Period
// seconds in each, in the share of them the Rain fills
vec2 water_rings(vec2 place, float cell, float period, float rain)
{
	vec2 f;
	vec2 i = water_cell_of(place, cell, f);
	float cycles = time / period + water_hash(i);
	float cycle = floor(cycles);
	float age = cycles - cycle;
	vec3 random = water_hash3(vec3(i, mod(cycle, 1024.0)));
	if (random.z > mix(0.2, 1.0, rain))
		return vec2(0.0);
	// the ring stays within its cell: it's faint by the time it gets to the edge, and fades out there
	vec2 to = (f - (0.3 + 0.4 * random.xy)) * cell;
	float away = length(to);
	float offset = away - age * 0.42 * cell;
	float wave = sin(offset * 180.0) * exp(-offset * offset * 2500.0);
	float fade = (1.0 - age) * (1.0 - age) * smoothstep(0.0, 0.08, min(min(f.x, f.y), min(1.0 - f.x, 1.0 - f.y)));
	return (to / max(away, 1e-4)) * (wave * fade);
}

// the slope the rings of the rain leave at Place, Away metres from the camera, and how much rougher the surface is where they
// aren't drawn one by one (Haze)
vec2 water_rain(vec2 place, float away, out float haze)
{
	float rain = clamp(water_fall.x, 0.0, 1.0);
	haze = 0.0;
	if (rain <= 0.01)
		return vec2(0.0);
	float near = 1.0 - smoothstep(WATER_RINGS_NEAR, WATER_RINGS_FAR, away);
	haze = rain * mix(0.2, 0.06 * rain, near);
	if (near <= 0.0)
		return vec2(0.0);
	// the large drops and, between them, the small quick ones
	vec2 slope = water_rings(place, 0.5, 0.9, rain) * 0.3 + water_rings(place + vec2(0.17, 0.09), 0.32, 0.6, rain) * 0.2;
	return slope * (near * mix(0.6, 1.0, rain));
}

// how much of the fragment a flake of the snow lying on the water covers, 0..1: Place and Away as for water_rain()
float water_flakes(vec2 place, float away)
{
	float snow = clamp(water_fall.y, 0.0, 1.0);
	float near = 1.0 - smoothstep(WATER_FLAKES_NEAR, WATER_FLAKES_FAR, away);
	if ((snow <= 0.01) || (near <= 0.0))
		return 0.0;
	const float cell = 0.1;
	vec2 f;
	vec2 i = water_cell_of(place, cell, f);
	// a flake at a time in a cell: it lies for water_fall.w seconds, then the cell waits half as long again for the next
	float cycles = time / (1.5 * water_fall.w) + water_hash(i);
	float cycle = floor(cycles);
	float lain = (cycles - cycle) * 1.5;
	vec3 random = water_hash3(vec3(i, mod(cycle, 1024.0)));
	if ((lain >= 1.0) || (random.z > 0.7 * snow))
		return 0.0;
	float away_of = length(f - (0.15 + 0.7 * random.xy)) * cell;
	return near * (1.0 - smoothstep(0.003, 0.006, away_of)) * (1.0 - lain * lain);
}

// shades the water at the coordinates of the material Coords with the normal of the ripples Wavenormal (the space of the tangents),
// the specular level Specularity and the roughness between the ripples Roughness, and writes the outputs. the colour is blended
// over what is behind (src_alpha, one_minus_src_alpha): the bottom stays seen as much as the water lets it through and the surface
// doesn't reflect it, the rest is the reflection and the light the water scatters back. where the ice lies (water_cover()) the
// ripples are stilled, and white ice, the snow on it and the slush hide the water and give back the light falling on them
void water_surface(vec2 coords, vec3 wavenormal, float specularity, float roughness)
{
	// the side of the surface the camera sees
	vec3 view_dir = normalize(-f_pos.xyz);
	vec3 geonormal = normalize(f_normal);
	float side = (dot(geonormal, view_dir) < 0.0) ? -1.0 : 1.0;
	geonormal *= side;
	// what covers the water here: the ice lies still, with the unevenness frozen into it
	vec3 world = mat3(inv_view) * f_pos.xyz;
	vec2 thickness = water_thickness(geonormal);
	water_cover_s cover = water_cover(world, mat3(inv_view) * geonormal, thickness.y);
	vec2 frozen = vec2(0.0);
	if (water_ice_drawn() && (water_fall.z > 1.5))
		frozen = water_slope((world.xz + camera_lo.xz) * 0.25) * 0.08;
	if (cover.ice + cover.slush > 0.0)
		wavenormal = normalize(mix(wavenormal, vec3(frozen * (1.0 - cover.snow), 1.0), max(cover.ice, cover.slush * 0.8)));
	roughness = water_cover_roughness(roughness, cover);
	vec3 fragnormal = normalize(f_tbn * wavenormal) * side;
	// what falls on it: the rings of the rain tilt the surface where it's open to the sky and liquid (the open water, the water
	// standing on the ice), the flakes of the snow lie on the open water for a moment
	float flake = 0.0;
	if (water_fall_drawn())
	{
		vec2 place = world.xz + camera_lo.xz;
		float away = length(f_pos.xyz);
		float open = 1.0 - sky_occlusion_cover(world + vec3(0.0, 0.05, 0.0));
		float liquid = open * (1.0 - cover.ice * (1.0 - 0.7 * cover.wet)) * (1.0 - cover.ice * cover.snow) * (1.0 - 0.7 * cover.slush);
		float haze;
		vec2 rings = water_rain(place, away, haze) * liquid;
		fragnormal = normalize(fragnormal + transpose(mat3(inv_view)) * vec3(-rings.x, 0.0, -rings.y));
		roughness = min(roughness + haze * liquid, 1.0);
		flake = water_flakes(place, away) * open * (1.0 - cover.ice) * (1.0 - cover.slush);
	}
	float NdotV = max(dot(fragnormal, view_dir), 1e-4);

	roughness = max(specular_antialiasing(fragnormal, roughness), MIN_ROUGHNESS);
	float f0 = 0.08 * specularity;
	// the share of the light the surface reflects, for its roughness and the angle it's seen at
	float fresnel = clamp(EnvBRDFApprox(vec3(f0), roughness, NdotV).x, 0.0, 1.0);
	float highlight = clamp(param[1].y, 0.0, 1.0);

	vec2 skyoccl = sky_occlusion_world(world, normalize(mat3(inv_view) * fragnormal));
	float shadow = 0.0;
	if ((lights_count > 0U) && (shadow_tone < 1.0))
		shadow = clamp(calc_shadow(), 0.0, 1.0);
	float cloudsun = (lights_count > 0U) ? cloud_shadow(world) : 0.0;

	// the lamps and the headlights: their light the water scatters, and their highlights. add_local_light() scales the highlight by
	// param[1].y, which the water materials give as the exponent of the old highlight
	spec_f0 = vec3(f0);
	spec_roughness = roughness;
	vec3 lampdiffuse = vec3(0.0);
	vec3 lampspecular = vec3(0.0);
	add_local_lights(fragnormal, lampdiffuse, lampspecular);
	lampspecular *= highlight / max(param[1].y, 1e-4);

	// what is reflected: the surroundings and the highlight of the sun
	float reflectionshare = clamp(param[1].z, 0.0, 1.0);
	// under the snow lying on the ice nothing is mirrored: the scene isn't searched for there
	float mirrored = 1.0 - cover.ice * cover.snow;
	vec3 reflected = water_reflection(fragnormal, roughness, fresnel * reflectionshare * mirrored, skyoccl.x) * (fresnel * reflectionshare);
	if (lights_count > 0U)
	{
		vec3 sunlight = lights[0].color * (SUN_DIFFUSE_SCALE * lights[0].intensity * cloudsun * skyoccl.y);
		reflected += sunlight * specular_light(normalize(-lights[0].dir), fragnormal, vec3(f0), roughness, SUN_BRDF_LIMIT) * ((1.0 - shadow) * highlight);
	}
	reflected += lampspecular;
	reflected *= mirrored;

	// how much of the bottom the water lets through, and the light it scatters back meanwhile
	vec3 colour = water_colour(coords);
	vec3 transmitted = vec3(1.0 - clamp(param[0].a, 0.0, 1.0));
	float shore = 1.0;
	if (thickness.x >= 0.0)
	{
		transmitted = exp(-water_absorption(colour) * min(thickness.x, 1.0e3));
		shore = smoothstep(0.0, WATER_SHORE_FADE + WATER_SHORE_FADE_DISTANCE * length(f_pos.xyz), thickness.y);
	}
	vec3 light = water_light(geonormal, skyoccl, shadow, cloudsun, lampdiffuse);
	vec3 scattered = light * colour * (vec3(1.0) - transmitted);
	// white ice, the snow on it and the slush hide the water and give the light back by their own colour, darker when wet; they
	// meet the shore as they are, without the fade of the water
	float solid = clamp(cover.ice * max(cover.white, cover.snow) + cover.slush * 0.7, 0.0, 1.0);
	if (solid > 0.0)
	{
		vec3 albedo = mix(mix(WATER_ICE_WHITE, WATER_ICE_SNOW, cover.snow), WATER_ICE_SLUSH, cover.slush / max(cover.slush + cover.ice, 1e-4));
		albedo *= 1.0 - 0.3 * cover.wet * cover.ice;
		scattered = mix(scattered, light * albedo, solid);
		transmitted *= 1.0 - solid;
		shore = mix(shore, 1.0, solid);
	}
	if (flake > 0.0)
	{
		scattered = mix(scattered, light * WATER_ICE_SNOW, flake);
		transmitted *= 1.0 - flake;
	}

	// blended over the bottom: alpha the share of it the surface hides, the colour what the surface adds divided by that share
	float through = dot(transmitted, vec3(0.2126, 0.7152, 0.0722)) * (1.0 - fresnel);
	float alpha = max(1.0 - through, 0.01);
	vec3 fragcolor = min((reflected + scattered * (1.0 - fresnel)) / alpha, vec3(32000.0));

	vec4 color = vec4(apply_fog(fragcolor), clamp(alpha * shore, 0.0, 1.0));
	if (POSTFX_ENABLED)
		out_color = color;
	else
		out_color = tonemap(color);
	if (MOTIONBLUR_ENABLED)
	{
		vec2 a = (f_clip_future_pos.xy / f_clip_future_pos.w) * 0.5 + 0.5;
		vec2 b = (f_clip_pos.xy / f_clip_pos.w) * 0.5 + 0.5;
		out_motion = vec4(a - b, 0.0, 0.0);
	}
}

#endif
