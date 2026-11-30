#version 460 core
#define STAGE_FRAGMENT 1
#include "common.glsl"
layout(location = 0) in vec3 f_normal;
layout(location = 2) in vec2 f_coord;
layout(location = 3) in vec4 f_pos;
layout(location = 8) in mat3 f_tbn;

layout(location = 4) in vec4 f_clip_pos;
layout(location = 5) in vec4 f_clip_future_pos;


layout(location = 0) out vec4 out_color;
#ifdef NO_MOTION_OUTPUT
// a pass without the velocity target: the writes go nowhere
vec4 out_motion;
#else
layout(location = 1) out vec4 out_motion;
#endif

#pragma param(color, 0, 0, 4, diffuse)
#pragma param(diffuse, 1, 0, 1, diffuse)
#pragma param(specular, 1, 1, 1, specular)
#pragma param(reflection, 1, 2, 1, one)
#pragma param(glossiness, 1, 3, 1, glossiness)
#pragma param(wave_strength, 2, 1, 1, one)
#pragma param(wave_speed, 2, 2, 1, one)
// the kind of the water for the ice on it (water_surface.glsl): 0 not said, 1 still, 2 slowly flowing, 3 fast flowing, -1 never frozen
#pragma param(water_kind, 2, 0, 1, zero)

#pragma texture(normalmap, 0, RGBA)
layout(set = MATERIAL_SET, binding = MATERIAL_TEXTURE_FIRST + 0) uniform sampler2D normalmap;

#pragma texture(dudvmap, 1, RGB)
layout(set = MATERIAL_SET, binding = MATERIAL_TEXTURE_FIRST + 1) uniform sampler2D dudvmap;

#pragma texture(diffuse, 2, sRGB_A)
layout(set = MATERIAL_SET, binding = MATERIAL_TEXTURE_FIRST + 2) uniform sampler2D diffuse;

#pragma texture(specgloss, 3, RGBA)
layout(set = MATERIAL_SET, binding = MATERIAL_TEXTURE_FIRST + 3) uniform sampler2D specgloss;


//wave distortion variables
float move_factor = 0.0;

#define WATER
#include "light_common.glsl"
#include "apply_fog.glsl"
#include "tonemapping.glsl"
#include "water_surface.glsl"

void main()
{
	// the realistic water (gfx.water.realistic, water_surface.glsl), its specular level and smoothness from the specgloss map
	if (water_realistic())
	{
		vec2 flow = water_flow(f_coord);
		vec2 coords = f_coord + flow;
		vec4 specgloss_texel = texture(specgloss, coords);
		// no ripples to work out where the ice has closed the water all over
		vec3 wavenormal = vec3(0.0, 0.0, 1.0);
		if (false == water_ice_all())
			wavenormal = water_wave_normal(f_coord, flow, length(f_pos.xyz));
		water_surface(coords, wavenormal, specgloss_texel.r, max(1.0 - specgloss_texel.g, water_roughness()));
		return;
	}

	//wave distortion
	move_factor += (param[2].z * time);
	move_factor = mod(move_factor, 1.0);
	vec2 texture_coords = f_coord;
	vec2 distorted_tex_coord = texture(dudvmap, vec2(texture_coords.x + move_factor, texture_coords.y)).rg * 0.1;
	distorted_tex_coord = texture_coords + vec2(distorted_tex_coord.x , distorted_tex_coord.y + move_factor);
	vec2 total_distorted_tex_coord = (texture(dudvmap, distorted_tex_coord).rg * 2.0 - 1.0 ) * param[2].y;
	// the ice on it (gfx.water.ice, water_surface.glsl), as far as the water drawn the old way shows it: stilled, whitened where
	// it's thick or under the snow, hiding the water there. without the depth of the water it doesn't grow from the shores
	water_cover_s cover = water_cover(mat3(inv_view) * f_pos.xyz, mat3(inv_view) * normalize(f_normal), -1.0);
	float solid = clamp(cover.ice * max(cover.white, cover.snow) + cover.slush * 0.7, 0.0, 1.0);
	texture_coords += total_distorted_tex_coord * (1.0 - cover.ice);

	vec4 tex_color = texture(diffuse, texture_coords);

	vec3 fragcolor = ambient * 0.25;
	
	vec3 normal;
	normal.xy = (texture(normalmap, texture_coords).rg * 2.0 - 1.0);
	normal.z = sqrt(1.0 - clamp((dot(normal.xy, normal.xy)), 0.0, 1.0));
	vec3 fragnormal = normalize(f_tbn * normalize(normal.xyz));
	float reflectivity = param[1].z * texture(normalmap, texture_coords ).a;
	vec4 specgloss_map = texture(specgloss, texture_coords);
	float specularity = specgloss_map.r;
	glossiness = specgloss_map.g * abs(param[1].w);
	metalic = specgloss_map.b;
	
	if (cover.ice + cover.slush > 0.0)
	{
		fragnormal = normalize(mix(fragnormal, normalize(f_normal), max(cover.ice, cover.slush * 0.8)));
		tex_color.rgb = mix(tex_color.rgb, mix(mix(WATER_ICE_WHITE, WATER_ICE_SNOW, cover.snow), WATER_ICE_SLUSH, cover.slush / max(cover.slush + cover.ice, 1e-4)), solid);
		// the snow lying on the ice mirrors nothing
		float matt = 1.0 - 0.9 * cover.ice * cover.snow;
		reflectivity *= matt;
		specularity *= matt;
		glossiness *= matt;
	}
	fragcolor = apply_lights(fragcolor, fragnormal, tex_color.rgb, reflectivity, specularity, shadow_tone);

	//fragcolor = mix(fragcolor, param[0].rgb, param[1].z);
//	fragcolor = (fragcolor * tex_color.rgb * param[1].z) + (fragcolor * (1.0 - param[1].z)); //multiply
	//fragcolor = ( max(fragcolor + param[0].rgb -1.0,0.0) * param[1].z + fragcolor * (1.0 - param[1].z)); //linear burn
	//fragcolor = ( min(param[0].rgb,fragcolor) * param[1].z + fragcolor * (1.0 - param[1].z)); //darken

	// fresnel effect
	vec3 view_dir = normalize(vec3(0.0f, 0.0f, 0.0f) - f_pos.xyz);
	float fresnel = pow(max(dot(normalize(f_normal), view_dir), 0.0), 0.2);
	float fresnel_inv = ((fresnel - 1.0 ) * -1.0 );
	
	vec4 color = vec4(apply_fog(fragcolor), max(clamp((fresnel_inv + param[0].a), 0.0, 1.0), solid));
    if (POSTFX_ENABLED)
    {
        out_color = color;
    }
    else
    {
        out_color = tonemap(color);
    }
	if (MOTIONBLUR_ENABLED)
	{
        vec2 a = (f_clip_future_pos.xy / f_clip_future_pos.w) * 0.5 + 0.5;;
        vec2 b = (f_clip_pos.xy / f_clip_pos.w) * 0.5 + 0.5;;
        
        out_motion = vec4(a - b, 0.0f, 0.0f);
	}
}
