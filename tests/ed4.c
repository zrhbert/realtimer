#include "../src/import.h"

static short test_ed4_graf_mouse (short form, const MFORM *address);

#undef graf_mouse
#define graf_mouse(a,b) test_ed4_graf_mouse(a,b)
#define daktstatus test_ed4_daktstatus
#define set_daktstat test_ed4_set_daktstat
#define close_daktstat test_ed4_close_daktstat
#define destroy_obj test_ed4_destroy_obj
#define var_get_value test_ed4_var_get_value
#define update_var test_ed4_update_var
#define MidiSendIm test_ed4_midi_send
#define MidiNewEv test_ed4_midi_new
#define MidiFreeEv test_ed4_midi_free
#define MidiTask test_ed4_task
#define top_window test_ed4_top_window
#define redraw_window test_ed4_redraw_window
#define open_window test_ed4_open_window
#define draw_object test_ed4_draw_object
#define search_window_object test_ed4_search_window_object
#define mt_lbox_set_items test_ed4_lbox_set_items
#define mt_lbox_update test_ed4_lbox_update
#define mt_lbox_ascroll_to test_ed4_lbox_scroll
#define mt_lbox_set_asldr test_ed4_lbox_slider
#define open_alert test_ed4_open_alert
#include "../src/ed4.c"
#undef top_window
#undef redraw_window
#undef open_window
#undef draw_object
#undef search_window_object
#undef open_alert
extern WINDOWP search_window_object (WORD class, WORD mode, OBJECT *object);
extern WORD open_alert (BYTE *message);

extern VOID top_window (WINDOWP window);
extern VOID redraw_window (WINDOWP window, CONST RECT *area);
extern BOOLEAN open_window (WINDOWP window);
extern VOID draw_object (WINDOWP window, WORD object);

static int capture_property, property_redraws, property_tops;
static int property_draws[ED4PATHLAST + 1];
static int property_mouse_calls;
static WINDOWP setup_target;
static WINDOW setup_dialog;
static BOOLEAN capture_setup;
static int lbox_sets, lbox_updates, lbox_scroll;
static int path_alerts;
static CHAR path_alert[256];
static BOOLEAN capture_path_alert;

WORD test_ed4_open_alert (BYTE *message)
{
    if (capture_path_alert)
    {
        path_alerts++;
        strcpy (path_alert, message);
        return 1;
    }
    return open_alert (message);
}

static BOOL test_ed4_preview_work (DISPOBJP object, RECT *area) { object->work = *area; return TRUE; }
void test_ed4_lbox_set_items (LIST_BOX *box, LBOX_ITEM *items, short *global)
{ lbox_sets++; }
void test_ed4_lbox_update (LIST_BOX *box, GRECT *rect, short *global)
{ lbox_updates++; }
void test_ed4_lbox_scroll (LIST_BOX *box, short first, GRECT *area, GRECT *slider, short *global)
{ lbox_scroll = first; }
void test_ed4_lbox_slider (LIST_BOX *box, short first, GRECT *rect, short *global) {}

WINDOWP test_ed4_search_window_object (WORD class, WORD mode, OBJECT *object)
{
	if (capture_setup) return &setup_dialog;
	return search_window_object (class, mode, object);
}

static short test_ed4_graf_mouse (short form, const MFORM *address)
{
    if (capture_property) { property_mouse_calls++; return 0; }
    return mt_graf_mouse (form, address, aes_global);
}

VOID test_ed4_draw_object (WINDOWP window, WORD object)
{
    if (capture_property) { if (object <= ED4PATHLAST) property_draws[object]++; return; }
    draw_object (window, object);
}

VOID test_ed4_top_window (WINDOWP window)
{
    if (capture_setup) { setup_target = window; return; }
    if (capture_property) { property_tops++; return; }
    top_window (window);
}

VOID test_ed4_redraw_window (WINDOWP window, CONST RECT *area)
{
    if (capture_property) { property_redraws++; return; }
    redraw_window (window, area);
}

BOOLEAN test_ed4_open_window (WINDOWP window)
{
    if (capture_property) { window->opened = 1; return TRUE; }
    return open_window (window);
}

VOID test_ed4_daktstatus (const BYTE *title, const BYTE *text) {}
static int progress_calls, destroyed;
VOID test_ed4_set_daktstat (WORD percent) { progress_calls++; }
VOID test_ed4_close_daktstat (VOID) { progress_calls++; }
VOID test_ed4_destroy_obj (RTMCLASSP module) { destroyed++; }
static int sent_count, sent_channel, sent_port, sent_pitch, sent_velocity;
static TMidiEv midi_event;
static LONG input_values[6];
static LONG record_value;

MidiEvPtr test_ed4_midi_new (SHORT type)
{
    mem_set (&midi_event, 0, sizeof (midi_event));
    midi_event.evType = type;
    return &midi_event;
}

VOID test_ed4_midi_free (void *event) {}
MidiEvPtr test_ed4_task (MkTaskPtr proc, LONG date, SHORT ref, LONG a1, LONG a2, LONG a3) { return NULL; }

LONG test_ed4_var_get_value (RTMCLASSP module, UWORD variable)
{
    if (variable == VAR_CMI_CHANNEL1) return 11;
    if (variable == VAR_CMI_PORT1) return 3;
    if (variable == VAR_CMI_CHANNEL2) return 12;
    if (variable == VAR_CMI_PORT2) return 4;
    if (variable == VAR_RECORD) return record_value;
    if (variable >= VAR_MAAX && variable <= VAR_MAEZ)
        return input_values[variable - VAR_MAAX];
    return 0;
}

VOID test_ed4_update_var (RTMCLASSP module, UWORD variable, LONG value, BOOL resend) {}

VOID test_ed4_midi_send (SHORT ref, void *event)
{
    sent_count++;
    sent_channel = Chan ((MidiEvPtr)event);
    sent_port = Port ((MidiEvPtr)event);
    sent_pitch = Pitch ((MidiEvPtr)event);
    sent_velocity = Vel ((MidiEvPtr)event);
}

static int test_ed4_paths (FILE *out)
{
    RTMCLASS module = {0};
    STATUS status = {0};
    WINDOW window = {0};
    SOUNDOBJ header = {0}, cue = {0};
    ED4POINT points[2] = {{1000,-40,0,-40,0},{5000,40,20,40,127}}, point;
    PUF_INF event = {0};
    KOOR_ALL koors = {0};
    TRACK_ALL tracks = {0};
    VOL_ALL volumes = {0};
    OBJECT *tree = ed4_property_tree ();
    DISPOBJ preview = {0};
    DISPOBJSTATUS preview_status = {0};
    char fake_box;
    int failures = 0;
    WORD i;
    MKINFO click = {0};
    header.next = header.prev = &header;
    module.status = &status; module.window = &window; window.module = &module;
    status.cue_list = &header;
    cue.path = ed4_path_new (points, 2);
    cue.motion = ED4_MOTION_PATH; cue.cue_time = 1000; cue.entry_time = 1000; cue.exit_time = 5000;
    cue.input_ch[0] = 3; cue.input_ch[1] = 4; cue.position[1].x = 5; cue.ev_vel = 90;
    if (!ed4_path_valid (points, 2) || !ed4_path_at (cue.path, 3000, &point) ||
        point.x || point.y != 10 || point.z || point.volume != 63 ||
        ed4_path_at (cue.path, 999, &point) || ed4_path_at (cue.path, 5001, &point))
    { fputs ("FAIL ED4 path interpolation or active range\n", out); failures++; }
    points[1].time = points[0].time;
    if (ed4_path_valid (points, 2))
    { fputs ("FAIL ED4 rejects unordered keyframes\n", out); failures++; }
    points[1].time = 5000;
    InsertSOByOwnTime (&cue, &header);
    event.koors = &koors; event.tracks = &tracks; event.volumes = &volumes;
    status.posit = 3000; module.special = 1; sent_count = 0;
    apply (&module, &event);
    apply (&module, &event);
    if (koors.koor[1].koor.x || koors.koor[1].koor.y != 10 || koors.koor[1].volume != 63 ||
        koors.koor[2].koor.x != 5 || tracks.track[1] != 3 || volumes.volume[1] != 63 || sent_count != 1)
    { fputs ("FAIL ED4 path playback, offsets or single trigger\n", out); failures++; }
    remove ("ED4PATH.CUE");
    if (!save_cues (&module, "ED4PATH.CUE"))
    { fputs ("FAIL ED4 path cue save\n", out); failures++; }
    RemoveSO (&cue);
    if (!load_cues (&module, "ED4PATH.CUE") || header.next == &header ||
        header.next->motion != ED4_MOTION_PATH || !header.next->path || header.next->path->count != 2 ||
        header.next->path->points[1].volume != 127)
    { fputs ("FAIL ED4 V3 cue path round trip\n", out); failures++; }
    else
    {
        property_window = &window; property_module = &module; window.object = tree;
        property_select (header.next);
        if (path_mode != ED4_MOTION_PATH || path_count != 2 || tree[ED4PATHBOX].ob_width <= 0)
        { fputs ("FAIL ED4 editor initializes path controls\n", out); failures++; }
        if (tree[ED4_PATH_CELL(0,0)].ob_type != G_BOXTEXT ||
            !is_state (tree, ED4_PATH_CELL(0,0), SELECTED) ||
            !is_state (tree, ED4_PATH_CELL(0,1), SELECTED) ||
            tree[ED4_PATH_CELL(0,0)].ob_spec.tedinfo->te_color != 0x1100 ||
            tree[ED4_PATH_CELL(0,2)].ob_spec.tedinfo->te_just != TE_RIGHT ||
            tree[ED4PATHHEAD].ob_spec.free_string[20] != 'X' ||
            tree[ED4PATHHEAD].ob_spec.free_string[38] != 'V' ||
            tree[ED4PATHLIST].ob_x + tree[ED4PATHLIST].ob_width != tree[ED4PATHUP].ob_x ||
            !is_flags (tree, ED4PATHSLIDER, HIDETREE) || !is_state (tree, ED4PATHUP, DISABLED))
        { fputs ("FAIL ED4 path cells must clear their background and align with headers and scrollbar\n", out); failures++; }
        set_ptext (tree, ED4PATHX, "-20");
        if (!property_dirty ())
        { fputs ("FAIL ED4 editor detects path field edits\n", out); failures++; }
        property_apply ();
        if (header.next->path->points[0].x != -20 || property_dirty ())
        { fputs ("FAIL ED4 Apply persists path edits and clears dirty state\n", out); failures++; }
        path_draft[0].time = 0; path_draft[1].time = 15750;
        property_path_fields (tree);
        window.exit_obj = ED4PATHINSERT;
        property_click (&window, &click);
        if (path_count != 3 || path_draft[0].time != 0 || path_draft[1].time != 1000 ||
            path_draft[2].time != 16750)
        { fputs ("FAIL ED4 Insert at zero shifts later points by one second\n", out); failures++; }
        property_path_load (header.next);
        path_selected = 1;
        property_path_fields (tree);
        window.exit_obj = ED4PATHINSERT;
        property_click (&window, &click);
        if (path_count != 3 || path_draft[0].time != 1000 || path_draft[1].time != 2000 ||
            path_draft[2].time != 5000)
        { fputs ("FAIL ED4 Insert defaults to one second after the previous point\n", out); failures++; }
        property_path_load (header.next);
        path_draft[1].time = 1500; path_selected = 1;
        property_path_fields (tree);
        window.exit_obj = ED4PATHINSERT;
        property_click (&window, &click);
        if (path_count != 3 || path_draft[1].time != 2000 || path_draft[2].time != 3000)
        { fputs ("FAIL ED4 Insert makes room for a one-second offset\n", out); failures++; }
        property_path_load (header.next);
        property_path_fields (tree);
        window.exit_obj = ED4PATHADD;
        property_click (&window, &click);
        property_click (&window, &click);
        if (path_count != 4 || path_draft[2].time != 6000 || path_draft[3].time != 7000)
        { fputs ("FAIL ED4 Add defaults to one second after each previous point\n", out); failures++; }
        path_draft[0].time = path_draft[1].time = 0;
        path_draft[2].time = path_draft[3].time = 15750;
        property_path_fields (tree);
        capture_path_alert = TRUE; path_alerts = 0;
        window.exit_obj = EC4CUEOK;
        property_click (&window, &click);
        if (path_alerts != 1 || !strstr (path_alert, "[0|1|0|0][]") ||
            header.next->path->count != 2 || path_count != 4 || path_draft[2].time != 15750)
        { fputs ("FAIL ED4 Apply rejects duplicate times without crashing or losing the draft\n", out); failures++; }
        capture_path_alert = FALSE;
        property_path_load (header.next);
        property_path_fields (tree);
        property_path_time (&window, ED4PATHTIME, 2000);
        if (path_draft[path_selected].time != 2000)
        { fputs ("FAIL ED4 TRA-style time update changes selected path point\n", out); failures++; }
        property_path_value (&window, ED4PATHV, 88);
        if (path_draft[path_selected].volume != 88)
        { fputs ("FAIL ED4 mouse value update changes selected volume\n", out); failures++; }
        path_count = 8;
        for (i = 2; i < 8; i++) { path_draft[i] = path_draft[1]; path_draft[i].time = 5000 + (i-1)*125; }
        property_path_scroll (&window, 2);
        property_path_list (tree, FALSE);
        if (path_start != 2 || strcmp (tree[ED4_PATH_CELL(0,0)].ob_spec.tedinfo->te_ptext, "3") ||
            !strstr (tree[ED4_PATH_CELL(0,1)].ob_spec.tedinfo->te_ptext, "00:00:05:125") ||
            is_flags (tree, ED4PATHSLIDER, HIDETREE) || is_state (tree, ED4PATHUP, DISABLED))
        { fputs ("FAIL ED4 fallback list scrolls multi-column rows\n", out); failures++; }
        path_list = (LIST_BOX *)&fake_box; path_wdialog = TRUE; path_list_checked = TRUE; window.opened = 1;
        property_path_list (tree, FALSE);
        if (!lbox_sets || !lbox_updates)
        { fputs ("FAIL ED4 uses WDIALOG list updates when available\n", out); failures++; }
        {
            struct SET_ITEM_args args = {0};
            args.tree = tree; args.obj_index = ED4_PATH_ROW(1); args.item = &path_items[4];
            property_wdlg_set (args);
            if (strcmp (tree[ED4_PATH_CELL(1,0)].ob_spec.tedinfo->te_ptext, "5"))
            { fputs ("FAIL WDIALOG callback renders separate point columns\n", out); failures++; }
        }
        path_list = NULL; path_wdialog = FALSE; window.opened = 0;
        path_count = 2; path_selected = 0;
        preview.status = &preview_status; preview.set_work = test_ed4_preview_work;
        path_preview = &preview; window.opened = 1;
        property_path_preview (&window, FALSE);
        if (preview_status.space.position[0].x != -20 || preview_status.space.volume[0] != 88 ||
            !preview_status.space.crosshair[0] || !preview_status.space.vol_line[0])
        { fputs ("FAIL ED4 preview follows selected XYZ and volume\n", out); failures++; }
        window.opened = 0; path_preview = NULL;
        path_count = 4;
        path_draft[0].time = 0; path_draft[1].time = 1000;
        path_draft[2].time = 15750; path_draft[3].time = 16000;
        property_path_fields (tree);
        property_apply ();
        if (header.next->path->count != 4 || header.next->path->points[3].time != 16000)
        { fputs ("FAIL ED4 Apply persists four valid path points\n", out); failures++; }
        property_window = NULL; property_module = NULL; property_event = NULL;
    }
    while (header.next != &header) DestroySO (header.next);
    ed4_path_release (cue.path); cue.path = NULL;
    ed4_path_release (property_original.path); property_original.path = NULL;
    remove ("ED4PATH.CUE");
    {
        FILE *legacy = fopen ("ED4PATH.CUE", "wb");
        LONG count = 1, size = ED4_CUE_V2_SIZE, next = 1;
        SOUNDOBJ old = {0};
        old.cue_time = 1250; old.volume = 77;
        if (legacy)
        {
            fputs ("ED4 CUE V2\n", legacy);
            fwrite (&count, sizeof (count), 1, legacy);
            fwrite (&size, sizeof (size), 1, legacy);
            fwrite (&next, sizeof (next), 1, legacy);
            fwrite (&old, size, 1, legacy);
            fclose (legacy);
            if (!load_cues (&module, "ED4PATH.CUE") || header.next == &header ||
                header.next->motion != ED4_MOTION_SPEED || header.next->path)
            { fputs ("FAIL ED4 V2 cues still load as Speed\n", out); failures++; }
            while (header.next != &header) DestroySO (header.next);
        }
        remove ("ED4PATH.CUE");
    }
    return failures;
}

static int test_ed4_list_pixels (FILE *out)
{
    OBJECT *tree = ed4_property_tree ();
    WORD work_in[11], work_out[57], handle, width, height, cw, ch, old_handle = vdi_handle;
    WORD x, y, selected, unselected, index, color, i, failures = 0;
    WORD old_x = tree[ROOT].ob_x, old_y = tree[ROOT].ob_y;
    if (appl_init () < 0) return 0;
    handle = graf_handle (&width, &height, &cw, &ch);
    for (i = 0; i < 10; i++) work_in[i] = 1;
    work_in[10] = RC;
    v_opnvwk (work_in, &handle, work_out);
    if (!handle) { appl_exit (); return 0; }
    vdi_handle = handle;
    tree[ROOT].ob_x = 20; tree[ROOT].ob_y = 20;
    property_path_row_data (tree, 0, 0, TRUE);
    property_path_row_data (tree, 1, 1, FALSE);
    objc_offset (tree, ED4PATHLIST, &x, &y);
    objc_draw (tree, ED4PATHLIST, MAX_DEPTH, x, y, tree[ED4PATHLIST].ob_width, tree[ED4PATHLIST].ob_height);
    objc_offset (tree, ED4_PATH_CELL(0,2), &x, &y);
    v_get_pixel (handle, x+1, y+1, &index, &color);
    selected = work_out[13] > 2 ? color : index;
    objc_offset (tree, ED4_PATH_CELL(1,2), &x, &y);
    v_get_pixel (handle, x+1, y+1, &index, &color);
    unselected = work_out[13] > 2 ? color : index;
    if (selected == unselected)
    { fputs ("FAIL ED4 list selection does not paint opaque cell backgrounds\n", out); failures++; }
    tree[ROOT].ob_x = old_x; tree[ROOT].ob_y = old_y;
    v_clsvwk (handle); vdi_handle = old_handle; appl_exit ();
    return failures;
}

int test_ed4 (FILE *out)
{
    RTMCLASS module = {0};
    STATUS status = {0};
    SETUP setup = {0}, edited_setup = {0};
    EDIT actual = {0}, editing = {0};
    WINDOW window = {0}, dialog = {0};
    SOUNDOBJ header = {0}, first = {0}, second = {0};
    ED4_MSG msg = {0};
    MSG_RTM_POSIT transport = {0};
    SO_P event;
    PUF_INF current = {0}, previous = {0};
    KOOR_ALL current_koors = {0}, previous_koors = {0};
    TRACK_ALL current_tracks = {0}, previous_tracks = {0};
    VOL_ALL current_volumes = {0}, previous_volumes = {0};
    OBJECT *properties;
    SOUNDOBJ edited = {0};
    STR128 old_path;
    int failures = 0;
    failures += test_ed4_paths (out);
    failures += test_ed4_list_pixels (out);

    module.status = &status;
    module.actual = &actual;
    module.edited = &editing;
    module.window = &window;
    window.module = &module;
    module.reset = reset;
    actual.setup = &setup;
    editing.setup = &edited_setup;
    module.setup_length = sizeof (SETUP);
    module.get_dbox = get_dbox;
    module.set_dbox = set_dbox;
    module.get_edit = get_edit_obj;
    module.set_edit = set_edit_obj;
    module.set_ok = set_ok_obj;
    module.set_cancel = set_cancel_obj;
    status.cue_list = &header;
    header.next = header.prev = &header;
    for (sent_count = 0; sent_count < NUM_OBS; sent_count++)
        xrsrc_obfix (&rs_object[sent_count], 0);
    ed4_setup = rs_trindex[ED4_SETUP];
    ed4_raum = rs_trindex[ED4_RAUM];
    ed4_menu = rs_trindex[ED4_MENU];
    {
        MKINFO key = {0}; WORD title, item;
        key.alt = TRUE; key.scan_code = 0x1f; key.kreturn = 0x1f00;
        if (ed4_menu[8].ob_head != MED4SETUPS || ed4_menu[MED4SETUPS].ob_next != MED4INFOANZEIG ||
            ed4_menu[30].ob_head != MED4INNENRAUM || !is_menu_key (ed4_menu, &key, &title, &item) ||
            title != MED4INFO || item != MED4SETUPS)
        { fputs ("FAIL ED4 Info menu and Alt+S route to Setups\n", out); failures++; }
        setup_dialog.opened = 1; capture_setup = TRUE;
        handle_menu_mod (&window, MED4INFO, MED4SETUPS);
        capture_setup = FALSE;
        if (setup_target != &setup_dialog) { fputs ("FAIL ED4 Info > Setups opens dialog\n", out); failures++; }
    }
    dialog.object = ed4_setup;
    dialog.flags = WI_MODELESS;
    if (define_setup (&dialog, &module) != &module || dialog.module != &module ||
        !setup_dialog_window (&dialog))
    {
        fputs ("FAIL ED4 setup dialog does not bind its module\n", out);
        failures++;
    }
    setup.rot_x = 20;
    module.set_edit (&module);
    module.set_dbox (&module);
    setup_dialog_snapshot (&dialog);
    if (!setup_dialog_action (&dialog, ED4OK) || !setup_dialog_action (&dialog, ED4CANCEL))
    {
        fputs ("FAIL ED4 setup does not use shared Apply/Undo actions\n", out);
        failures++;
    }
    set_ptext (ed4_setup, ED4GRAFIKX, "35");
    module.get_dbox (&module);
    dialog.exit_obj = ED4OK;
    click_setup (&dialog, NULL);
    if (setup.rot_x != 35 || edited_setup.rot_x != 35 || dialog.flags & WI_DLCLOSE)
    {
        fputs ("FAIL ED4 Apply does not update settings and stay open\n", out);
        failures++;
    }
    set_ptext (ed4_setup, ED4GRAFIKX, "45");
    module.get_dbox (&module);
    dialog.exit_obj = ED4CANCEL;
    click_setup (&dialog, NULL);
    if (setup.rot_x != 35 || edited_setup.rot_x != 35 || dialog.flags & WI_DLCLOSE)
    {
        fputs ("FAIL ED4 Undo does not restore settings and stay open\n", out);
        failures++;
    }
    input_values[0] = 10; input_values[1] = 12; input_values[2] = 20;
    input_values[3] = 40; input_values[4] = 30; input_values[5] = 50;
    precalc (&module);
    if (status.pos_x != 40 * MAXKOOR / MAXPERCENT ||
        status.pos_y != -50 * MAXKOOR / MAXPERCENT || status.speed.z != 10)
    {
        fputs ("FAIL ED4 defaults to MAE inputs\n", out);
        failures++;
    }
    dialog.exit_obj = ED4INPUTMAA;
    click_setup (&dialog, NULL);
    if (setup.input_source != ED4_INPUT_MAE || edited_setup.input_source != ED4_INPUT_MAA ||
        !get_checkbox (ed4_setup, ED4INPUTMAA) || get_checkbox (ed4_setup, ED4INPUTMAE))
    {
        fputs ("FAIL ED4 input switch edits MAA without applying it\n", out);
        failures++;
    }
    dialog.exit_obj = ED4OK;
    click_setup (&dialog, NULL);
    precalc (&module);
    if (setup.input_source != ED4_INPUT_MAA || status.pos_x != 10 * MAXKOOR / MAXPERCENT ||
        status.pos_y != -20 * MAXKOOR / MAXPERCENT || status.speed.z != 4)
    {
        fputs ("FAIL ED4 Apply activates MAA X/Y/Z inputs\n", out);
        failures++;
    }
    dialog.exit_obj = ED4INPUTMAET;
    click_setup (&dialog, NULL);
    dialog.exit_obj = ED4CANCEL;
    click_setup (&dialog, NULL);
    if (setup.input_source != ED4_INPUT_MAA || edited_setup.input_source != ED4_INPUT_MAA ||
        !get_checkbox (ed4_setup, ED4INPUTMAA) || get_checkbox (ed4_setup, ED4INPUTMAE))
    {
        fputs ("FAIL ED4 Undo restores the selected input source\n", out);
        failures++;
    }
    setup_dialog_free (&dialog);
    sent_count = 0;
    status.speed.z = 5;
    status.volume = 100;
    status.sync = TRUE;
    {
        MSG_SET_VAR control = {VAR_ED4_PLAY, FALSE};
        record_value = TRUE;
        status.record = TRUE;
        message (&module, SET_VAR, &control);
        if (status.sync || status.record)
        { fputs ("FAIL ED4 deactivation stops recording\n", out); failures++; }
        control.value = TRUE;
        message (&module, SET_VAR, &control);
        if (!status.sync || !status.record)
        { fputs ("FAIL ED4 activation restores transport recording\n", out); failures++; }
        record_value = FALSE;
    }
    status.posit = 1000;
    first.cue_time = 1000;
    first.speed.z = 5;
    first.volume = 77;
    first.input_ch[0] = 3;
    second.cue_time = 2000;
    second.speed.z = 10;
    second.volume = 88;
    msg.in1 = &first;
    if (CountSO (&header) != 1)
    {
        fputs ("FAIL ED4 empty cue count includes header\n", out);
        failures++;
    }
    if (!InsertSOByOwnTime (&first, &header) || !InsertSOByOwnTime (&second, &header) ||
        FindSOByTime (1500, &header) != &first || CountSO (&header) != 3)
    {
        fputs ("FAIL ED4 cue ordering and count\n", out);
        failures++;
    }
    if (first.sequence <= 0 || second.sequence <= first.sequence ||
        FindSOBySequence (first.sequence, &header) != &first)
    {
        fputs ("FAIL ED4 assigns stable ordered cue IDs\n", out);
        failures++;
    }
    ComputeSOTimes (&first);
    if (first.entry_time >= first.cue_time || first.exit_time <= first.cue_time)
    {
        fputs ("FAIL ED4 cue entry/exit timing\n", out);
        failures++;
    }
    transport.posit = 2000;
    message (&module, RTM_POSIT, &transport);
    if (status.posit != 2000)
    {
        fputs ("FAIL ED4 transport position\n", out);
        failures++;
    }
    message (&module, GET_NUM_EVENTS, &msg);
    if (msg.long_out != 3)
    {
        fputs ("FAIL ED4 cue message count\n", out);
        failures++;
    }
    remove ("ED4TEST.CUE");
    if (!save_cues (&module, "ED4TEST.CUE"))
    {
        fputs ("FAIL ED4 cue persistence save\n", out);
        failures++;
    }
    RemoveSO (&first);
    RemoveSO (&second);
    if (!load_cues (&module, "ED4TEST.CUE") || CountSO (&header) != 3)
    {
        fputs ("FAIL ED4 cue persistence load\n", out);
        failures++;
    }
    event = header.next;
    if (event->cue_time != 1000 || event->volume != 77 || event->next->cue_time != 2000 ||
        event->sequence != first.sequence || event->next->sequence != second.sequence)
    {
        fputs ("FAIL ED4 cue persistence restores ordered data\n", out);
        failures++;
    }
    msg.in1 = event;
    message (&module, DELETE_EVENT, &msg);
    if (CountSO (&header) != 2 || header.next->cue_time != 2000)
    {
        fputs ("FAIL ED4 delete event removes only the selected cue\n", out);
        failures++;
    }
    while (header.next != &header) DestroySO (header.next);
    remove ("ED4TEST.CUE");
    {
        FILE *legacy;
        LONG count = 1, size = ED4_CUE_V2_SIZE - sizeof (LONG);
        first.sequence = 0;
        legacy = fopen ("ED4TEST.CUE", "wb");
        if (legacy)
        {
            fputs ("ED4 CUE V1\n", legacy);
            fwrite (&count, sizeof (count), 1, legacy);
            fwrite (&size, sizeof (size), 1, legacy);
            fwrite (&first, size, 1, legacy);
            fclose (legacy);
            next_sequence = 1;
            if (!load_cues (&module, "ED4TEST.CUE") || header.next == &header ||
                header.next->sequence != 1)
            {
                fputs ("FAIL ED4 legacy cues receive stable sequence IDs\n", out);
                failures++;
            }
            while (header.next != &header) DestroySO (header.next);
            remove ("ED4TEST.CUE");
        }
    }
    {
        SOUNDOBJ late = {0}, early = {0};
        late.cue_time = 2000; early.cue_time = 1000;
        InsertSOByOwnTime (&late, &header);
        InsertSOByOwnTime (&early, &header);
        if (header.next != &early || header.next->next != &late ||
            early.sequence <= late.sequence)
        {
            fputs ("FAIL ED4 sorts cues by time without changing stable IDs\n", out);
            failures++;
        }
        RemoveSO (&early);
        RemoveSO (&late);
    }
    properties = ed4_property_tree ();
    if (properties[EC4CUESTORE].ob_y != properties[EC4CUEPREVIOUS].ob_y ||
        properties[EC4CUERECALL].ob_y != properties[EC4CUEPREVIOUS].ob_y ||
        properties[EC4CUEID].ob_y != properties[EC4CUEPREVIOUS].ob_y ||
        properties[EC4CUEOK].ob_y != properties[EC4CUEPREVIOUS].ob_y ||
        properties[EC4CUESTORE].ob_height != properties[EC4CUEPREVIOUS].ob_height ||
        properties[EC4CUEOK].ob_x + properties[EC4CUEOK].ob_width > properties[ROOT].ob_width)
    {
        fputs ("FAIL ED4 cue navigation and actions do not fit one compact row\n", out);
        failures++;
    }
    {
        WINDOW bottom = {0};
        DISPOBJP object;
        LIST_P element;
        WORD work_in[11], work_out[57], handle, width, height, cell_w, cell_h, i, old_handle = vdi_handle;
        if (appl_init () < 0) { failures++; return failures; }
        handle = graf_handle (&width, &height, &cell_w, &cell_h);
        for (i = 0; i < 10; i++) work_in[i] = 1;
        work_in[10] = RC;
        v_opnvwk (work_in, &handle, work_out);
        vdi_handle = handle;
        bottom.scroll.w = 320; bottom.scroll.h = 200; bottom.work = bottom.scroll;
        bottom.dispobjs = list_create ();
        create_displayobs (&bottom);
        element = list_next (list_next (bottom.dispobjs));
        object = (DISPOBJP)element->key;
        TextCellSize (&cell_w, &cell_h);
        if (object->work.x != 2 || object->work.w != 317 ||
            object->work.h != cell_h + 1 || object->work.y + object->work.h != bottom.scroll.h - 1 ||
            !(object->status->text.mode & TextClear) || !(object->status->text.mode & TextFrame) ||
            !(object->status->text.mode & TextDividers) ||
            strcmp (object->text[0], "Input: %ld") || strcmp (object->text[1], " X: %ld") ||
            strcmp (object->text[5], " Obj-Spd: %ld"))
        { fputs ("FAIL ED4 bottom values share a frame and one blank between fields\n", out); failures++; }
        bottom.module = &module;
        status.new = TRUE;
        wi_start_mod (&bottom);
        if (object->work.x != 2 || object->work.w != 317 || object->work.y + object->work.h != bottom.scroll.h - 1)
        { fputs ("FAIL ED4 redraw preserves the inset bottom frame\n", out); failures++; }
        status.new = FALSE;
        object->delete (object);
        element = list_next (bottom.dispobjs);
        object = (DISPOBJP)element->key;
        object->delete (object);
        list_destroy (bottom.dispobjs);
        v_clsvwk (handle); vdi_handle = old_handle; appl_exit ();
    }
    edited.cue_time = 1250;
    edited.entry_time = 1000;
    edited.exit_time = 2000;
    edited.speed.x = 2;
    edited.speed.y = -3;
    edited.speed.z = 5;
    edited.volume = 99;
    edited.input_ch[0] = 4;
    edited.input_ch[7] = 31;
    edited.position[7].x = -12;
    edited.position[7].y = 13;
    edited.position[7].z = 14;
    edited.ev_key = 60;
    edited.ev_vel = 90;
    property_set (properties, &edited);
    mem_set (&first, 0, sizeof (first));
    property_get (properties, &first);
    if (first.cue_time != 1250 || first.entry_time != 1000 || first.exit_time != 2000 ||
        first.speed.x != 2 || first.speed.y != -3 || first.speed.z != 5 ||
        first.volume != 99 || first.input_ch[0] != 4 || first.input_ch[7] != 31 ||
        first.position[7].x != -12 || first.position[7].y != 13 ||
        first.position[7].z != 14 || first.ev_key != 60 || first.ev_vel != 90)
    {
        fputs ("FAIL ED4 property editor round-trips cue fields\n", out);
        failures++;
    }
    {
        WINDOW property = {0};
        MKINFO mk = {0};
        SOUNDOBJ selected = {0};
        LONG id;
        if (properties[ROOT].ob_tail != EC4CUELAST ||
            properties[EC4CUELAST].ob_next != ROOT ||
            !is_flags (properties, ED4PATHLAST, LASTOB))
        {
            fputs ("FAIL ED4 editor root tail must end at Last for AES parent lookup\n", out);
            failures++;
        }
        else
        {
            WORD x, y;
            objc_offset (properties, EC4CUELAST, &x, &y);
            if (x != properties[ROOT].ob_x + properties[EC4CUELAST].ob_x ||
                y != properties[ROOT].ob_y + properties[EC4CUELAST].ob_y)
            {
                fputs ("FAIL ED4 Last button resolves to the editor root in AES\n", out);
                failures++;
            }
        }
        property.object = properties;
        property.module = NULL;
        property_window = &property;
        property_module = &module;
        selected.sequence = 42;
        selected.cue_time = 1250;
        selected.volume = 77;
        property_select (&selected);
        if (property_dirty () || !strstr (sequence_label, "42"))
        {
            fputs ("FAIL ED4 editor shows the cue ID and starts clean\n", out);
            failures++;
        }
        SetPWord (properties, EC4VOLUME, 88);
        if (!property_dirty ())
        {
            fputs ("FAIL ED4 editor detects unapplied changes\n", out);
            failures++;
        }
        property_set (properties, &property_original);
        if (property_dirty ())
        {
            fputs ("FAIL ED4 Undo restores editor fields\n", out);
            failures++;
        }
        capture_property = TRUE;
        property.opened = 1;
        mem_set (property_draws, 0, sizeof (property_draws));
        selected.volume = 88;
        property_set (properties, &selected);
        if (property_draws[EC4VOLUME] != 1 || property_draws[EC4SPEEDX] ||
            property_draws[EC4CUEID])
        {
            fputs ("FAIL ED4 redraws only changed property values\n", out);
            failures++;
        }
        property.opened = 0;
        capture_property = FALSE;
        selected.volume = 77;
        property_set (properties, &selected);
        {
            SOUNDOBJ other = {0};
            header.next = header.prev = &header;
            selected.sequence = 42; selected.volume = 77;
            other.sequence = 43; other.volume = 88;
            InsertSOByOwnTime (&selected, &header);
            InsertSOByOwnTime (&other, &header);
            property_select (&selected);
            property_set_id (43);
            SetPWord (properties, EC4VOLUME, 99);
            property_store (FALSE);
            if (other.volume != 99 || selected.volume != 77)
            {
                fputs ("FAIL ED4 Store copies edited values to the indicated cue\n", out);
                failures++;
            }
            property_store (TRUE);
            if (selected.volume != 99 || selected.sequence != 42)
            {
                fputs ("FAIL ED4 Recall copies indicated cue values without changing current ID\n", out);
                failures++;
            }
            property_edge (TRUE);
            if (property_event != &other || property_target_id () != 43)
            {
                fputs ("FAIL ED4 Last selects the highest cue ID\n", out);
                failures++;
            }
            RemoveSO (&selected);
            RemoveSO (&other);
        }
        capture_property = TRUE;
        property_redraws = property_tops = 0;
        ed4_module = &module;
        status.cue_list = &header;
        header.next = header.prev = &header;
        selected.sequence = 43;
        InsertSOByOwnTime (&selected, &header);
        hidden = 0;
        property_mouse_calls = 0;
        property_open_at (&window, &selected);
        if (property_redraws || !property.opened || hidden != 0 || property_mouse_calls)
        {
            fputs ("FAIL ED4 editor opens once and restores the mouse\n", out);
            failures++;
        }
        property_redraws = 0;
        hidden = 0;
        property_mouse_calls = 0;
        property_open_at (&window, &selected);
        if (property_redraws || property_tops != 1 || hidden != 0 || property_mouse_calls)
        {
            fputs ("FAIL selecting the current ED4 cue restores the mouse without redrawing\n", out);
            failures++;
        }
        capture_property = FALSE;
        RemoveSO (&selected);
        status.property_open = FALSE;
        property_window = NULL;
        property_module = NULL;
        property_event = NULL;
        ed4_module = NULL;
    }
    {
            module.special = 1;
            sent_count = 0;
            send_event (&module, 128, 90);
            if (sent_count != 1 || sent_channel != 12 || sent_port != 4 ||
                sent_pitch != 0 || sent_velocity != 90)
            {
                fputs ("FAIL ED4 routes second-system MIDI to configured port/channel\n", out);
                failures++;
            }
            current.koors = &current_koors; previous.koors = &previous_koors;
            current.tracks = &current_tracks; previous.tracks = &previous_tracks;
            current.volumes = &current_volumes; previous.volumes = &previous_volumes;
            current_tracks.track[1] = previous_tracks.track[1] = 0;
            current_tracks.track[2] = previous_tracks.track[2] = 1;
            current_koors.koor[1].koor.x = 1;
            status.midi_new = FALSE;
            sent_count = 0;
            midi_out_ed4 (&module, &current, &previous, FALSE);
            if (sent_count != 1 || sent_pitch != 0 || sent_velocity != 65)
            {
                fputs ("FAIL ED4 MIDI dirty flags are isolated per signal\n", out);
                failures++;
            }
            status.tmp_event = current;
            status.old_event = previous;
            status.posit = 0;
            status.play = TRUE;
            status.midi_new = TRUE;
            modulep[1] = &module;
            module.apply = apply;
            play_task_ed4 (0, 1, status.play_generation, 0, 0);
            if (!status.play || status.posit != QUANT || status.z_cursor != 5)
            {
                fputs ("FAIL ED4 playback advances transport and cursor\n", out);
                failures++;
            }
            transport.posit = QUANT;
            message (&module, RTM_STOP, &transport);
            if (status.play)
            {
                fputs ("FAIL ED4 transport stop halts playback\n", out);
                failures++;
            }
            modulep[1] = NULL;
    }
    progress_calls = destroyed = 0;
    status.cue_list = &header;
    strcpy (old_path, setup_path);
    strcpy (setup_path, "NOEXIST\\");
    destroy_mod (&module);
    if (status.cue_list != &header || destroyed)
    {
        fputs ("FAIL ED4 shutdown preserves cues when saving fails\n", out);
        failures++;
    }
    strcpy (setup_path, old_path);
    destroy_mod (&module);
    if (progress_calls || destroyed != 1)
    {
        fputs ("FAIL ED4 shutdown touches missing progress dialog or skips cleanup\n", out);
        failures++;
    }
    remove ("ED4.CUE");
    return failures;
}
