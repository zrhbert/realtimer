#include "../src/import.h"
#include "../src/global.h"
#include "../src/frame.h"
#include "../src/realtspc.h"
#include "../src/dispobj.h"
#include <mint/cookie.h>

int test_frame (FILE *out)
{
	WINDOW window = {0};
	RECT old_desk = desk, area = {64, 64, 401, 300};
	WORD work_in[11], work_out[57], i, x, y, pixel, color, handle;
	WORD old_colors = colors, old_handle = vdi_handle, info[7], screen_handle;
	LONG eddi;
	BOOLEAN has_eddi;
	BOOLEAN framed;
	DISPOBJP object;
	WORD palette[8];
	int failures = 0;

	if (!frame_bitmap_default (4, TRUE) || frame_bitmap_default (4, FALSE) ||
	    frame_bitmap_default (8, TRUE) || frame_bitmap_default (16, TRUE) ||
	    frame_bitmap_default (24, TRUE))
	{
		fputs ("FAIL automatic EdDI selection did not preserve low depth and disable high depth\n", out);
		failures++;
	}
	{
		WORD data;
		MFDB bitmap = {&data, 400, 200, 25, 0, 8, 0, 0, 0};
		if (!frame_bitmap_geometry (&bitmap, 8))
		{
			fputs ("FAIL planar 8-bit EdDI bitmap geometry was rejected\n", out);
			failures++;
		}
		bitmap.fd_nplanes = 16;
		if (!frame_bitmap_geometry (&bitmap, 16))
		{
			fputs ("FAIL planar 16-bit EdDI bitmap geometry was rejected\n", out);
			failures++;
		}
		bitmap.fd_nplanes = 8;
		if (frame_bitmap_geometry (&bitmap, 16))
		{
			fputs ("FAIL planar EdDI bitmap with fewer planes than the screen was accepted\n", out);
			failures++;
		}
		bitmap.fd_nplanes = 1;
		bitmap.fd_wdwidth = 200;
		if (!frame_bitmap_geometry (&bitmap, 8) || frame_bitmap_geometry (&bitmap, 16))
		{
			fputs ("FAIL packed EdDI bitmap stride did not account for screen depth\n", out);
			failures++;
		}
		bitmap.fd_wdwidth = 400;
		if (!frame_bitmap_geometry (&bitmap, 16))
		{
			fputs ("FAIL packed 16-bit EdDI bitmap geometry was rejected\n", out);
			failures++;
		}
		bitmap.fd_stand = 1;
		if (frame_bitmap_geometry (&bitmap, 16))
		{
			fputs ("FAIL standard-format EdDI bitmap geometry was accepted\n", out);
			failures++;
		}
	}
	if (appl_init () < 0) return 1;
	vdi_handle = graf_handle (&x, &y, &x, &y);
	for (i = 0; i < 10; i++) work_in[i] = 1;
	work_in[10] = RC;
	v_opnvwk (work_in, &vdi_handle, work_out);
	screen_handle = vdi_handle;
	colors = work_out[13];
	wind_get (DESK, WF_WORKXYWH, &desk.x, &desk.y, &desk.w, &desk.h);
	{
		WINDOW puf = {0};
		RECT outer, saved = desk;
		desk.x = 0; desk.y = 0; desk.w = 800; desk.h = 600;
		puf.class = CLASS_PUF;
		puf.kind = NAME | CLOSER | MOVER | SIZER;
		puf.work.x = puf.scroll.x = 769;
		puf.work.y = puf.scroll.y = 83;
		puf.work.w = puf.scroll.w = 470;
		puf.work.h = 737; puf.scroll.h = 721;
		clamp_window_window (&puf);
		wind_calc (WC_BORDER, puf.kind, puf.work.x, puf.work.y, puf.work.w, puf.work.h,
		           &outer.x, &outer.y, &outer.w, &outer.h);
		if (outer.x < 0 || outer.y < 0 || outer.x + outer.w > 800 || outer.y + outer.h > 600 ||
		    puf.scroll.h != puf.work.h - 16 || puf.scroll.w != puf.work.w)
		{
			fputs ("FAIL oversized PUF outer and scroll dimensions exceed desktop\n", out);
			failures++;
		}
		puf.work.x = puf.scroll.x = 100;
		puf.work.y = puf.scroll.y = 100;
		puf.work.w = puf.scroll.w = 200;
		puf.work.h = puf.scroll.h = 150;
		clamp_window_window (&puf);
		if (puf.work.x != 100 || puf.work.y != 100 || puf.work.w != 200 || puf.work.h != 150)
		{
			fputs ("FAIL fitting PUF window changed position or dimensions\n", out);
			failures++;
		}
		desk = saved;
	}
	window.class = CLASS_A3D;
	window.opened = 1;
	window.handle = DESK;
	window.scroll = area;
	set_clip (TRUE, &area);
	window.dispobjs = list_create ();
	object = CreateSpaceDispobj (&window, WUERFEL, 0, &area);
	if (object)
	{
		SPACESTATP space = &object->status->space;
		RECT dirty = area;
		object->new = FALSE;
		space->kneu = TRUE;
		space->display[1] = TRUE;
		list_rear_insert (window.dispobjs, list_new_el ((KEYTYPE)object));
		if (frame_display_dirty (&window, &dirty))
		{
			fputs ("FAIL unchanged A3D scene requested a redraw and mouse hide\n", out);
			failures++;
		}
		space->position[1].x = 25;
		if (!frame_display_dirty (&window, &dirty))
		{
			fputs ("FAIL changed A3D scene did not request a redraw\n", out);
			failures++;
		}
	}
	frame_force (FRAME_DIRECT);
	if (frame_method () != FRAME_DIRECT || frame_begin (&window, &area) || window.frame)
	{
		fputs ("FAIL forced direct frame must not allocate or redirect\n", out);
		failures++;
	}
	has_eddi = Getcookie (C_EdDI, &eddi) == 0;
	frame_force (FRAME_BITMAP);
	if (!has_eddi && frame_method () != FRAME_DIRECT)
	{
		fputs ("FAIL bitmap method without EdDI must use direct drawing\n", out);
		failures++;
	}
	frame_force (FRAME_AUTO);
	for (i = 0; i < 8; i++) palette[i] = signal_color (i);
	if (colors > 4 && (palette[0] == BLACK || palette[0] == palette[1]))
	{
		fputs ("FAIL NVDI screen palette did not provide distinct signal colours\n", out);
		failures++;
	}
	if (frame_method () == FRAME_BITMAP)
	{
		RECT odd = {120, 85, 244, 208};
		WORD xy[4] = {235, 180, 235, 210}, extra[4] = {210, 207, 220, 207};
		frame_close (&window);
		window.scroll = odd;
		set_clip (TRUE, &odd);
		if (frame_begin (&window, &odd))
		{
			vsf_color (vdi_handle, WHITE);
			frame_v_recfl (vdi_handle, (WORD[4]){120, 85, 363, 292});
			line_default (vdi_handle);
			frame_v_pline (vdi_handle, 2, xy);
			frame_v_pline (vdi_handle, 2, extra);
			{
				WORD wrong[4] = {10, 10, 20, 20};
				vs_clip (screen_handle, TRUE, wrong);
			}
			frame_end (&window, &odd);
			v_get_pixel (vdi_handle, 235, 200, &pixel, &color);
			if ((colors > 2 ? color : pixel) != (colors > 2 ? BLACK : 1))
			{
				fputs ("FAIL EdDI unaligned window lost a copied line\n", out);
				failures++;
			}
			v_get_pixel (vdi_handle, 216, 207, &pixel, &color);
			if ((colors > 2 ? color : pixel) != (colors > 2 ? BLACK : 1))
			{
				fputs ("FAIL EdDI unaligned window lost a horizontal copied line\n", out);
				failures++;
			}
			frame_close (&window);
		}
		window.scroll = area;
		set_clip (TRUE, &area);
	}
	frame_info (info);
	fprintf (out, "FRAME method %d size %dx%d planes %d machine %d mode %d probe %d\n",
	         info[0], info[1], info[2], info[3], info[4], info[5], info[6]);
	{
		VOID *logical = Logbase ();
	framed = frame_begin (&window, &area);
	if (has_eddi && !framed)
	{
		WORD bitmap[9];
		frame_bitmap_info (bitmap);
		fprintf (out, "FAIL EdDI bitmap did not open: handle %d addr %04x%04x planes %d\n",
		         bitmap[0], bitmap[1], bitmap[2], bitmap[3]);
		failures++;
	}
	if (framed)
	{
		WORD xy[4] = {70, 70, 75, 75};
		if (frame_method () == FRAME_BITMAP)
		{
			WORD bitmap[9];
			frame_bitmap_info (bitmap);
			if (bitmap[3] <= 0 || bitmap[4] < area.w || bitmap[5] < area.h ||
			    bitmap[6] < (bitmap[4] + 15) / 16 || bitmap[7] != 0 ||
			    (bitmap[3] != 1 && bitmap[3] < bitmap[8]) ||
			    (bitmap[3] == 1 && bitmap[8] > 1 &&
			     bitmap[6] < ((LONG)bitmap[4] * bitmap[8] + 15) / 16))
			{
				fprintf (out, "FAIL EdDI bitmap geometry: planes %d size %dx%d stride %d stand %d screen %d\n",
				         bitmap[3], bitmap[4], bitmap[5], bitmap[6], bitmap[7], bitmap[8]);
				failures++;
			}
			for (i = 0; i < 8; i++)
				if (signal_color (i) != palette[i])
				{
					fprintf (out, "FAIL bitmap handle changed signal %d: screen %d bitmap %d handles %d/%d\n",
					         i, palette[i], signal_color (i), screen_handle, frame_screen_handle ());
					failures++;
					break;
				}
		}
		vsf_interior (vdi_handle, FIS_SOLID);
		vsf_color (vdi_handle, BLACK);
		frame_v_recfl (vdi_handle, xy);
		frame_end (&window, &area);
		v_get_pixel (vdi_handle, 72, 72, &pixel, &color);
		if (Logbase () != logical || (colors > 2 ? color : pixel) != (colors > 2 ? BLACK : 1))
		{
			fputs ("FAIL frame copy or logical screen restoration\n", out);
			failures++;
		}
		{
			WORD far[4] = {400, 300, 405, 305};
			WORD bitmap_pixel = -1, bitmap_color = -1;
			framed = frame_begin (&window, &area);
			if (framed)
			{
				vsf_color (vdi_handle, BLACK);
				frame_v_recfl (vdi_handle, far);
				v_get_pixel (vdi_handle, 338, 238, &bitmap_pixel, &bitmap_color);
				frame_end (&window, &area);
				v_get_pixel (vdi_handle, 402, 302, &pixel, &color);
				if ((colors > 2 ? color : pixel) != (colors > 2 ? BLACK : 1))
				{
					WORD bitmap[9];
					frame_bitmap_info (bitmap);
					fprintf (out, "FAIL large frame copy: handle %d addr %04x%04x planes %d size %dx%d stride %d stand %d screen %d bitmap %d/%d physical %d/%d\n",
					         bitmap[0], bitmap[1], bitmap[2], bitmap[3], bitmap[4], bitmap[5],
					         bitmap[6], bitmap[7], bitmap[8], bitmap_pixel, bitmap_color, pixel, color);
					failures++;
				}
			}
		}
		if (frame_method () == FRAME_BITMAP)
		{
			WORD xy[4] = {70, 70, 75, 75};
			window.flags = WI_JUNK;
			if (frame_replay (&window, &area))
			{
				fputs ("FAIL A3D exposure replayed stale bitmap instead of redrawing the scene\n", out);
				failures++;
			}
			window.flags = 0;
			vsf_color (vdi_handle, WHITE);
			vr_recfl (vdi_handle, xy);
			window.flags = WI_JUNK;
			window.class = CLASS_PUF;
			if (!frame_replay (&window, &area))
			{
				fputs ("FAIL EdDI frame did not replay its cached bitmap\n", out);
				failures++;
			}
			v_get_pixel (vdi_handle, 72, 72, &pixel, &color);
			if ((colors > 2 ? color : pixel) != (colors > 2 ? BLACK : 1))
			{
				fputs ("FAIL EdDI exposure replay lost cached pixels\n", out);
				failures++;
			}
			window.flags = 0;
			window.class = CLASS_A3D;
		}
		frame_close (&window);
		if (window.frame)
		{
			fputs ("FAIL frame close leaked its window buffer\n", out);
			failures++;
		}
		if (frame_method () == FRAME_BITMAP)
		{
			window.class = CLASS_PUF;
			window.milli = 1;
			if (frame_begin (&window, &area))
			{
				frame_end (&window, &area);
				window.flags = WI_JUNK;
				if (!frame_replay (&window, &area))
				{
					fputs ("FAIL PUF EdDI exposure did not replay while its timer was armed\n", out);
					failures++;
				}
				frame_close (&window);
			}
			window.class = CLASS_A3D;
			window.milli = 0;
			window.flags = 0;
		}
	}
		if (object) object->delete (object);
		list_destroy (window.dispobjs);
	}
	if (!has_eddi && info[4] == 2 && info[5] >= 0)
	{
		frame_force (FRAME_SCREEN);
		if (frame_method () != FRAME_SCREEN)
		{
			fputs ("FAIL native TT redirected-screen probe did not select B\n", out);
			failures++;
		}
	}
	frame_force (FRAME_DIRECT);
	handle = vdi_handle;
	if (handle) v_clsvwk (handle);
	vdi_handle = old_handle;
	colors = old_colors;
	desk = old_desk;
	appl_exit ();
	return failures;
}
