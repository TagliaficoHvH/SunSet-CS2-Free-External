#pragma once

// HLSL for mesh_gpu player chams (skinned triangles, per-segment visibility).
// Compiled at runtime via D3DCompile; keep in sync with mesh_gpu_vertex / cbuffer layouts.

namespace systems::chams_shaders {

	inline constexpr const char* vertex_hlsl = R"(
cbuffer FrameCB : register( b0 )
{
	float4x4 view_proj;
	float4 vis_color;
	float4 occ_color;
	uint vis_mode;
	uint global_vis;
	uint wireframe;
	float wireframe_density;
};

StructuredBuffer<float4x4> bones : register( t0 );

cbuffer SegmentVisCB : register( b1 )
{
	float segment_vis[ 64 ];
};

struct VS_INPUT
{
	float3 position : POSITION;
	uint4 joints : BLENDINDICES;
	float4 weights : BLENDWEIGHT;
	uint segment_id : TEXCOORD0;
	uint triangle_id : TEXCOORD1;
};

struct VS_OUTPUT
{
	float4 position : SV_POSITION;
	nointerpolation uint segment_id : TEXCOORD0;
	nointerpolation uint triangle_id : TEXCOORD1;
};

VS_OUTPUT main( VS_INPUT input )
{
	float3 world = float3( 0.0f, 0.0f, 0.0f );
	float total = 0.0f;

	[ unroll ]
	for ( int i = 0; i < 4; ++i )
	{
		if ( input.weights[ i ] <= 1e-6f )
		{
			continue;
		}

		const uint joint = input.joints[ i ];
		if ( joint >= 256u )
		{
			continue;
		}

		const float4 local = float4( input.position, 1.0f );
		const float4 skinned = mul( local, bones[ joint ] );
		world += skinned.xyz * input.weights[ i ];
		total += input.weights[ i ];
	}

	if ( total <= 1e-6f )
	{
		world = input.position;
	}
	else
	{
		world /= total;
	}

	VS_OUTPUT output;
	output.position = mul( float4( world, 1.0f ), view_proj );
	output.segment_id = input.segment_id;
	output.triangle_id = input.triangle_id;
	return output;
}
)";

	inline constexpr const char* pixel_hlsl = R"(
cbuffer FrameCB : register( b0 )
{
	float4x4 view_proj;
	float4 vis_color;
	float4 occ_color;
	uint vis_mode;
	uint global_vis;
	uint wireframe;
	float wireframe_density;
};

cbuffer SegmentVisCB : register( b1 )
{
	float segment_vis[ 64 ];
};

StructuredBuffer<float> triangle_vis : register( t1 );

struct PS_INPUT
{
	float4 position : SV_POSITION;
	nointerpolation uint segment_id : TEXCOORD0;
	nointerpolation uint triangle_id : TEXCOORD1;
};

float4 main( PS_INPUT input ) : SV_TARGET
{
	if ( wireframe != 0u && wireframe_density < 0.999f )
	{
		const uint hash = ( input.triangle_id * 2654435761u >> 24 ) & 255u;
		clip( wireframe_density * 255.0f + 0.5f - ( float )hash );
	}

	float vis_w = ( global_vis != 0u ) ? 1.0f : 0.0f;

	if ( vis_mode == 1u )
	{
		const uint seg = min( input.segment_id, 63u );
		vis_w = step( 0.5f, segment_vis[ seg ] );
	}
	else if ( vis_mode == 2u )
	{
		const uint tri = input.triangle_id;
		if ( tri < 65536u )
		{
			vis_w = step( 0.5f, triangle_vis[ tri ] );
		}
	}

	return lerp( occ_color, vis_color, vis_w );
}
)";

} // namespace systems::chams_shaders
