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
#include "../src/ed4.c"

VOID test_ed4_daktstatus (const BYTE *title, const BYTE *text) {}
static int progress_calls, destroyed;
VOID test_ed4_set_daktstat (WORD percent) { progress_calls++; }
VOID test_ed4_close_daktstat (VOID) { progress_calls++; }
VOID test_ed4_destroy_obj (RTMCLASSP module) { destroyed++; }
static int sent_count, sent_channel, sent_port, sent_pitch, sent_velocity;
static TMidiEv midi_event;
static LONG input_values[6];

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

    module.status = &status;
    module.actual = &actual;
    module.edited = &editing;
    module.window = &window;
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
    if (event->cue_time != 1000 || event->volume != 77 || event->next->cue_time != 2000)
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
    properties = ed4_property_tree ();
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
            play_task_ed4 (0, 1, 0, 0, 0);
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
