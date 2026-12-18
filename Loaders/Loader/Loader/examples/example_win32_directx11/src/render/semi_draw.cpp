//
// Created by n08i40k on 26.07.2024.
//

#include "semi_draw.h"

#include "../../imgui/imgui_internal.h"
#include "../dynamic_size/imgui_dynamic_size.h"

extern int
ClipPolygonShape(
	ImVec2* src_points,
	int     num_src_points,
	ImVec2* dest_points,
	int     allocated_dest_points,
	ImVec2  clip_rect_min,
	ImVec2  clip_rect_max);

static void
AddSubtractedRect(
	ImDrawList*   draw_list,
	const ImVec2& a_min,
	const ImVec2& a_max,
	const ImVec2& a_min_uv,
	const ImVec2& a_max_uv,
	ImVec2*       b_points,
	int           num_b_points,
	const ImU32   background_col,
	const ImU32   foreground_col) {
	// Early out without drawing anything if A is zero-size
	if (a_min.x >= a_max.x || a_min.y >= a_max.y)
		return;

	// First clip B to A
	const int max_clipped_points = num_b_points + 4;
	// 	ImVec2*   clipped_b_points   = b_points;
	// const int num_clipped_points = num_b_points;
	auto*     clipped_b_points   = static_cast<ImVec2*>(alloca(max_clipped_points * sizeof(ImVec2))); //-V630
	const int num_clipped_points = ClipPolygonShape(b_points,
	                                                num_b_points,
	                                                clipped_b_points,
	                                                max_clipped_points,
	                                                a_min,
	                                                a_max);
	IM_ASSERT(num_clipped_points >= 0); // -1 would indicate max_clipped_points was too small, which shouldn't happen

	b_points     = clipped_b_points;
	num_b_points = num_clipped_points;

	if (num_clipped_points == 0) {
		if ((background_col >> 24) == 0)
			return;
		// B is entirely outside A, so just draw A as-is
		draw_list->PrimReserve(6, 4);
		draw_list->PrimRectUV(a_min, a_max, a_min_uv, a_max_uv, background_col);
	}
	else {
		if ((foreground_col >> 24) > 0) {
			for (size_t i{}; i < num_b_points; ++i)
				draw_list->PathLineTo(b_points[i]);
			auto vert_start_idx = static_cast<ImDrawIdx>(draw_list->_VtxCurrentIdx);
			draw_list->PathFillConcave(foreground_col);
			auto vert_end_idx = static_cast<ImDrawIdx>(draw_list->_VtxCurrentIdx);
			ImGui::ShadeVertsLinearUV(draw_list, vert_start_idx, vert_end_idx, a_min, a_max, a_min_uv, a_max_uv, true);
		}

		if ((background_col >> 24) == 0)
			return;

		// We need to generate clipped geometry
		// To do this we walk the inner polygon and connect each edge to one of the four corners of our rectangle based on the quadrant their normal points at
		const int max_verts   = num_b_points + 4; // Inner points plus the four corners
		const int max_indices = (num_b_points * 3) + (4 *
			3); // Worst case is one triangle per inner edge and then four filler triangles
		draw_list->PrimReserve(max_indices, max_verts);

		auto* idx_write = draw_list->_IdxWritePtr;
		auto* vtx_write = draw_list->_VtxWritePtr;
		auto  inner_idx = static_cast<ImDrawIdx>(draw_list->_VtxCurrentIdx); // Starting index for inner vertices

		// Write inner vertices
		const auto pos_to_uv_scale = (a_max_uv - a_min_uv) / (a_max -
			a_min); // Guaranteed never to be a /0 because we check for zero-size A above
		const auto pos_to_uv_offset = (a_min_uv / pos_to_uv_scale) - a_min;

		// Helper that generates an interpolated UV based on position
#define LERP_UV(x_pos, y_pos) (ImVec2(((x_pos) + pos_to_uv_offset.x) * pos_to_uv_scale.x, ((y_pos) + pos_to_uv_offset.y) * pos_to_uv_scale.y))
		for (int i = 0; i < num_b_points; i++) {
			vtx_write[i].pos = b_points[i];
			vtx_write[i].uv  = LERP_UV(b_points[i].x, b_points[i].y);
			vtx_write[i].col = background_col;
		}
#undef LERP_UV

		vtx_write += num_b_points;

		// Write outer vertices
		auto outer_idx = static_cast<ImDrawIdx>(inner_idx + num_b_points); // Starting index for outer vertices

		ImVec2 outer_verts[4];
		outer_verts[0] = ImVec2(a_min.x, a_min.y); // X- Y- (quadrant 0, top left)
		outer_verts[1] = ImVec2(a_max.x, a_min.y); // X+ Y- (quadrant 1, top right)
		outer_verts[2] = ImVec2(a_max.x, a_max.y); // X+ Y+ (quadrant 2, bottom right)
		outer_verts[3] = ImVec2(a_min.x, a_max.y); // X- Y+ (quadrant 3, bottom left)

		vtx_write[0].pos = outer_verts[0];
		vtx_write[0].uv  = ImVec2(a_min_uv.x, a_min_uv.y);
		vtx_write[0].col = background_col;
		vtx_write[1].pos = outer_verts[1];
		vtx_write[1].uv  = ImVec2(a_max_uv.x, a_min_uv.y);
		vtx_write[1].col = background_col;
		vtx_write[2].pos = outer_verts[2];
		vtx_write[2].uv  = ImVec2(a_max_uv.x, a_max_uv.y);
		vtx_write[2].col = background_col;
		vtx_write[3].pos = outer_verts[3];
		vtx_write[3].uv  = ImVec2(a_min_uv.x, a_max_uv.y);
		vtx_write[3].col = background_col;

		draw_list->_VtxCurrentIdx += num_b_points + 4;
		draw_list->_VtxWritePtr += num_b_points + 4;

		// Now walk the inner vertices in order
		auto last_inner_vert      = b_points[num_b_points - 1];
		int  last_inner_vert_idx  = num_b_points - 1;
		int  last_outer_vert_idx  = -1;
		int  first_outer_vert_idx = -1;

		// Triangle-area based check for degenerate triangles
		// Min area (0.1f) is doubled (* 2.0f) because we're calculating (area * 2) here
#define IS_DEGENERATE(a, b, c) (ImFabs((((a).x * ((b).y - (c).y)) + ((b).x * ((c).y - (a).y)) + ((c).x * ((a).y - (b).y)))) < (0.1f * 2.0f))

		// Check the winding order of the inner vertices using the sign of the triangle area, and set the outer vertex winding to match
		int outer_vertex_winding = (((b_points[0].x * (b_points[1].y - b_points[2].y)) + (b_points[1].x * (b_points[2].y
			                           - b_points[0].y)) + (b_points[2].x * (b_points[0].y - b_points[1].y))) < 0.0f)
		                           ? -1
		                           : 1;
		for (int inner_vert_idx = 0; inner_vert_idx < num_b_points; inner_vert_idx++) {
			auto current_inner_vert = b_points[inner_vert_idx];

			// Calculate normal (not actually normalized, as for our purposes here it doesn't need to be)
			ImVec2 normal(current_inner_vert.y - last_inner_vert.y, -(current_inner_vert.x - last_inner_vert.x));

			// Calculate the outer vertex index based on the quadrant the normal points at (0=top left, 1=top right, 2=bottom right, 3=bottom left)
			int outer_vert_idx = (ImFabs(normal.x) > ImFabs(normal.y))
			                     ? ((normal.x >= 0.0f)
			                        ? ((normal.y > 0.0f)
			                           ? 2
			                           : 1)
			                        : ((normal.y > 0.0f)
			                           ? 3
			                           : 0))
			                     : ((normal.y >= 0.0f)
			                        ? ((normal.x > 0.0f)
			                           ? 2
			                           : 3)
			                        : ((normal.x > 0.0f)
			                           ? 1
			                           : 0));

			// Write the main triangle (connecting the inner edge to the corner)
			if (auto outer_vert = outer_verts[outer_vert_idx];
				!IS_DEGENERATE(last_inner_vert, current_inner_vert, outer_vert)) {
				idx_write[0] = static_cast<ImDrawIdx>(inner_idx + last_inner_vert_idx);
				idx_write[1] = static_cast<ImDrawIdx>(inner_idx + inner_vert_idx);
				idx_write[2] = static_cast<ImDrawIdx>(outer_idx + outer_vert_idx);
				idx_write += 3;
			}

			// We don't initially know which outer vertex we are going to start from, so set that here when processing the first inner vertex
			if (first_outer_vert_idx == -1) {
				first_outer_vert_idx = outer_vert_idx;
				last_outer_vert_idx  = outer_vert_idx;
			}

			// Now walk the outer edge and write any filler triangles needed (connecting outer edges to the inner vertex)
			while (outer_vert_idx != last_outer_vert_idx) {
				int next_outer_vert_idx = (last_outer_vert_idx + outer_vertex_winding) & 3;
				if (!IS_DEGENERATE(outer_verts[last_outer_vert_idx],
				                   outer_verts[next_outer_vert_idx],
				                   last_inner_vert)) {
					idx_write[0] = static_cast<ImDrawIdx>(outer_idx + last_outer_vert_idx);
					idx_write[1] = static_cast<ImDrawIdx>(outer_idx + next_outer_vert_idx);
					idx_write[2] = static_cast<ImDrawIdx>(inner_idx + last_inner_vert_idx);
					idx_write += 3;
				}
				last_outer_vert_idx = next_outer_vert_idx;
			}

			last_inner_vert     = current_inner_vert;
			last_inner_vert_idx = inner_vert_idx;
		}

		// Write remaining filler triangles for any un-traversed outer edges
		if (first_outer_vert_idx != -1) {
			while (first_outer_vert_idx != last_outer_vert_idx) {
				int next_outer_vert_idx = (last_outer_vert_idx + outer_vertex_winding) & 3;
				if (!IS_DEGENERATE(outer_verts[last_outer_vert_idx],
				                   outer_verts[next_outer_vert_idx],
				                   last_inner_vert)) {
					idx_write[0] = static_cast<ImDrawIdx>(outer_idx + last_outer_vert_idx);
					idx_write[1] = static_cast<ImDrawIdx>(outer_idx + next_outer_vert_idx);
					idx_write[2] = static_cast<ImDrawIdx>(inner_idx + last_inner_vert_idx);
					idx_write += 3;
				}
				last_outer_vert_idx = next_outer_vert_idx;
			}
		}
#undef IS_DEGENERATE

		int used_indices        = static_cast<int>(idx_write - draw_list->_IdxWritePtr);
		draw_list->_IdxWritePtr = idx_write;
		draw_list->PrimUnreserve(max_indices - used_indices, 0);
	}
}

void
ImGui::SemiDraw(
	ImDrawList*  draw_list,
	const ImVec2 min,
	const ImVec2 max,
	const ImU32  foreground_col,
	const ImU32  background_col,
	float        rounding) {
	if (draw_list->_Path.Size < 3) {
		draw_list->_Path.Size = 0;
		return;
	}

	int   inner_rect_points_count = draw_list->_Path.Size;
	auto* inner_rect_points       = static_cast<ImVec2*>(alloca(inner_rect_points_count * sizeof(ImVec2))); //-V630
	memcpy(inner_rect_points, draw_list->_Path.Data, inner_rect_points_count * sizeof(ImVec2));
	draw_list->_Path.Size = 0;

	ImRect white_uv_rect; {
		const auto  white_uv        = GImGui->DrawListSharedData.TexUvWhitePixel;
		const auto* container_atlas = GetFont()->ContainerAtlas;

		const auto tex_width  = static_cast<float>(container_atlas->TexWidth);
		const auto tex_height = static_cast<float>(container_atlas->TexHeight);

		white_uv_rect = ImRect{
			white_uv,
			ImVec2(((white_uv.x * tex_width) + 1) / tex_width,
			       ((white_uv.y * tex_height) + 1) / tex_height)
		};
	}

	if (rounding > 0.5F) {
		rounding -= 0.5F;
		PushFont(GImGui->IO.Fonts->Fonts[DYNAMIC_FONT_MONO_CIRCLE]);

		ImRect circle_top_left;
		ImRect circle_top_right;
		ImRect circle_bottom_right;
		ImRect circle_bottom_left; {
			const auto* circle_glyph = GetFont()->FindGlyph(L'\xe906');

			const ImVec2 glyph_pos{circle_glyph->U0, circle_glyph->V0};
			const auto   glyph_uv_part = (ImVec2{circle_glyph->U1, circle_glyph->V1} - glyph_pos) / 2;

			circle_top_left = {glyph_pos, glyph_pos + glyph_uv_part};

			auto glyph_new_pos = glyph_pos + ImVec2{glyph_uv_part.x, 0};
			circle_top_right   = {glyph_new_pos, glyph_new_pos + glyph_uv_part};

			glyph_new_pos       = glyph_pos + glyph_uv_part;
			circle_bottom_right = {glyph_new_pos, glyph_new_pos + glyph_uv_part};

			glyph_new_pos      = glyph_pos + ImVec2{0, glyph_uv_part.y};
			circle_bottom_left = {glyph_new_pos, glyph_new_pos + glyph_uv_part};
		} {
			// Top Left rounding
			AddSubtractedRect(
				draw_list,
				min,
				min + ImVec2{rounding, rounding},
				circle_top_left.Min,
				circle_top_left.Max,
				inner_rect_points,
				inner_rect_points_count,
				background_col,
				foreground_col);

			// Top Right rounding
			AddSubtractedRect(
				draw_list,
				{max.x - rounding, min.y},
				{max.x, min.y + rounding},
				circle_top_right.Min,
				circle_top_right.Max,
				inner_rect_points,
				inner_rect_points_count,
				background_col,
				foreground_col);

			// Bottom Right rounding
			AddSubtractedRect(
				draw_list,
				max - ImVec2{rounding, rounding},
				max,
				circle_bottom_right.Min,
				circle_bottom_right.Max,
				inner_rect_points,
				inner_rect_points_count,
				background_col,
				foreground_col);

			// Bottom Left rounding
			AddSubtractedRect(
				draw_list,
				{min.x, max.y - rounding},
				{min.x + rounding, max.y},
				circle_bottom_left.Min,
				circle_bottom_left.Max,
				inner_rect_points,
				inner_rect_points_count,
				background_col,
				foreground_col);
		}

		// Top line
		AddSubtractedRect(
			draw_list,
			{min.x + rounding, min.y},
			{max.x - rounding, min.y + rounding},
			white_uv_rect.Min,
			white_uv_rect.Max,
			inner_rect_points,
			inner_rect_points_count,
			background_col,
			foreground_col);
		// Center line
		AddSubtractedRect(
			draw_list,
			{min.x, min.y + rounding},
			{max.x, max.y - rounding},
			white_uv_rect.Min,
			white_uv_rect.Max,
			inner_rect_points,
			inner_rect_points_count,
			background_col,
			foreground_col);
		// Bottom line
		AddSubtractedRect(
			draw_list,
			{min.x + rounding, max.y - rounding},
			{max.x - rounding, max.y},
			white_uv_rect.Min,
			white_uv_rect.Max,
			inner_rect_points,
			inner_rect_points_count,
			background_col,
			foreground_col);

		PopFont();
	}
	else {
		AddSubtractedRect(
			draw_list,
			min,
			max,
			white_uv_rect.Min,
			white_uv_rect.Max,
			inner_rect_points,
			inner_rect_points_count,
			background_col,
			foreground_col);
	}
}
