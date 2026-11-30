#include "player.h"
#include <math.h>
#include <string.h>

static const double k_speeds[] = {1.0, 1.25, 1.5, 2.0, 0.5};
static const char *k_speed_labels[] = {"1.0x", "1.25x", "1.5x", "2.0x", "0.5x"};

/* --- 8-Way Borderless Edge Resize --- */
static gboolean detect_resize_edge(GtkWidget *window, double x, double y, GdkSurfaceEdge *out_edge)
{
    int w = gtk_widget_get_width(window);
    int h = gtk_widget_get_height(window);
    const double margin = 22.0;

    if (gtk_window_is_maximized(GTK_WINDOW(window)) ||
        gtk_window_is_fullscreen(GTK_WINDOW(window)))
        return FALSE;

    gboolean left = (x >= 0 && x <= margin);
    gboolean right = (x >= w - margin && x <= w);
    gboolean top = (y >= 0 && y <= margin);
    gboolean bottom = (y >= h - margin && y <= h);

    if (top && left) { *out_edge = GDK_SURFACE_EDGE_NORTH_WEST; return TRUE; }
    if (top && right) { *out_edge = GDK_SURFACE_EDGE_NORTH_EAST; return TRUE; }
if (bottom && left) { *out_edge = GDK_SURFACE_EDGE_SOUTH_WEST; return TRUE; }
if (bottom && right) { *out_edge = GDK_SURFACE_EDGE_SOUTH_EAST; return TRUE; }
if (left) { *out_edge = GDK_SURFACE_EDGE_WEST; return TRUE; }
if (right) { *out_edge = GDK_SURFACE_EDGE_EAST; return TRUE; }
if (top) { *out_edge = GDK_SURFACE_EDGE_NORTH; return TRUE; }
if (bottom) { *out_edge = GDK_SURFACE_EDGE_SOUTH; return TRUE; }
return FALSE;
}
static const char *cursor_name_for_edge(GdkSurfaceEdge edge)
{
switch (edge)
{
case GDK_SURFACE_EDGE_NORTH_WEST:
case GDK_SURFACE_EDGE_SOUTH_EAST:
return "nwse-resize";
case GDK_SURFACE_EDGE_NORTH_EAST:
case GDK_SURFACE_EDGE_SOUTH_WEST:
return "nesw-resize";
case GDK_SURFACE_EDGE_WEST:
case GDK_SURFACE_EDGE_EAST:
return "ew-resize";
case GDK_SURFACE_EDGE_NORTH:
case GDK_SURFACE_EDGE_SOUTH:
return "ns-resize";
default:
return "default";
}
}
static void on_window_border_motion(GtkEventControllerMotion *ctrl, double x, double y, gpointer user_data)
{
(void)ctrl;
GtkWidget *window = GTK_WIDGET(user_data);
GdkSurfaceEdge edge;
if (detect_resize_edge(window, x, y, &edge))
gtk_widget_set_cursor_from_name(window, cursor_name_for_edge(edge));
else
gtk_widget_set_cursor_from_name(window, NULL);
}
static void on_window_border_pressed(GtkGestureClick *gesture, int n_press, double x, double y, gpointer user_data)
{
(void)n_press;
GtkWidget *window = GTK_WIDGET(user_data);
GdkSurfaceEdge edge;
if (detect_resize_edge(window, x, y, &edge))
{
GtkNative *native = gtk_widget_get_native(window);
GdkSurface *surface = gtk_native_get_surface(native);
GdkEvent *event = gtk_gesture_get_last_event(GTK_GESTURE(gesture), NULL);
if (GDK_IS_TOPLEVEL(surface) && event != NULL)
{
gdk_toplevel_begin_resize(GDK_TOPLEVEL(surface), edge,
gdk_event_get_device(event), GDK_BUTTON_PRIMARY,
x, y, gdk_event_get_time(event));
gtk_gesture_set_state(GTK_GESTURE(gesture), GTK_EVENT_SEQUENCE_CLAIMED);
}
}
}
/* --- Drag-and-Drop Handlers --- */
static void set_drop_hover_visual(PlayerState *state, gboolean active)
{
if (!state)
return;
state->is_drop_hover = active;
GtkWidget *stage = state->video_canvas ? gtk_widget_get_parent(state->video_canvas) : NULL;
if (stage)
{
if (active)
gtk_widget_add_css_class(stage, "drop-active");
else
gtk_widget_remove_css_class(stage, "drop-active");
}
if (state->bg_canvas)
gtk_widget_queue_draw(state->bg_canvas);
}
static GdkDragAction on_drop_enter(GtkDropTarget *target, double x, double y, gpointer user_data)
{
(void)target;
(void)x;
(void)y;
set_drop_hover_visual((PlayerState *)user_data, TRUE);
return GDK_ACTION_COPY;
}
static void on_drop_leave(GtkDropTarget *target, gpointer user_data)
{
(void)target;
set_drop_hover_visual((PlayerState *)user_data, FALSE);
}
static gboolean on_drop_received(GtkDropTarget *target, const GValue *value, double x, double y, gpointer user_data)
{
(void)target;
(void)x;
(void)y;
PlayerState *state = (PlayerState *)user_data;
set_drop_hover_visual(state, FALSE);
if (G_VALUE_HOLDS(value, GDK_TYPE_FILE_LIST))
{
GdkFileList *fl = g_value_get_boxed(value);
if (!fl)
return FALSE;
GSList *files = gdk_file_list_get_files(fl);
player_load_file_list(state, files);
return (state->current_file != NULL);
}
if (G_VALUE_HOLDS(value, G_TYPE_FILE))
{
GFile *gf = G_FILE(g_value_get_object(value));
g_autofree char *path = gf ? g_file_get_path(gf) : NULL;
if (path)
{
player_load_path(state, path);
return (state->current_file != NULL);
}
return FALSE;
}
if (G_VALUE_HOLDS(value, G_TYPE_STRING))
{
const char *text = g_value_get_string(value);
if (!text || *text == '\0')
return FALSE;
GSList *files = NULL;
char **lines = g_strsplit_set(text, "\r\n", -1);
for (int i = 0; lines && lines[i] != NULL; i++)
{
char *line = g_strstrip(lines[i]);
if (*line == '\0' || *line == '#')
continue;
GFile *gf = g_str_has_prefix(line, "file://")
? g_file_new_for_uri(line)
: g_file_new_for_path(line);
files = g_slist_append(files, gf);
}
g_strfreev(lines);
if (files)
{
player_load_file_list(state, files);
g_slist_free_full(files, g_object_unref);
return (state->current_file != NULL);
}
}
return FALSE;
}
/* --- Live Theme Callback --- */
static void on_live_theme_changed(const BlurredTheme *theme, gpointer user_data)
{
PlayerState *state = (PlayerState *)user_data;
if (!state)
return;
blurred_theme_apply_css(theme, state->window, state->dynamic_css);
if (state->bg_canvas)
gtk_widget_queue_draw(state->bg_canvas);
}
/* --- Header & Transport Sync --- */
static void format_time_usec(gint64 usec, char *buf, size_t buf_sz)
{
if (usec < 0)
usec = 0;
gint64 total_sec = usec / G_USEC_PER_SEC;
gint64 hrs = total_sec / 3600;
gint64 mins = (total_sec % 3600) / 60;
gint64 secs = total_sec % 60;
if (hrs > 0)
g_snprintf(buf, buf_sz, "%" G_GINT64_FORMAT ":%02" G_GINT64_FORMAT ":%02" G_GINT64_FORMAT, hrs, mins, secs);
else
g_snprintf(buf, buf_sz, "%02" G_GINT64_FORMAT ":%02" G_GINT64_FORMAT, mins, secs);
}
void update_player_header_info(PlayerState *state)
{
if (!state)
return;
if (state->title_label)
{
if (state->current_file)
{
g_autofree char *base = g_filename_display_basename(state->current_file);
gtk_label_set_text(GTK_LABEL(state->title_label), base);
}
else
{
gtk_label_set_text(GTK_LABEL(state->title_label), "Blurred Player");
}
}
if (state->meta_label)
{
int total = state->playlist ? (int)state->playlist->len : 0;
int idx = (state->current_index >= 0) ? (state->current_index + 1) : 0;
if (total > 0)
{
g_autofree char *meta = g_strdup_printf("Playlist  •  %d / %d", idx, total);
gtk_label_set_text(GTK_LABEL(state->meta_label), meta);
}
else
{
gtk_label_set_text(GTK_LABEL(state->meta_label), "Drop video or folder to play");
}
}
}
static gboolean on_hide_controls_timeout(gpointer user_data);

static gboolean on_progress_tick(gpointer user_data)
{
PlayerState *state = (PlayerState *)user_data;
if (!state)
return G_SOURCE_REMOVE;

if (state->media_stream)
{
gboolean playing = gtk_media_stream_get_playing(state->media_stream);
if (!playing)
{
    if (state->hide_controls_timer_id > 0)
    {
        g_source_remove(state->hide_controls_timer_id);
        state->hide_controls_timer_id = 0;
    }
    if (state->transport_revealer && !gtk_revealer_get_reveal_child(GTK_REVEALER(state->transport_revealer)))
        gtk_revealer_set_reveal_child(GTK_REVEALER(state->transport_revealer), TRUE);
}
else if (state->hide_controls_timer_id == 0 &&
         state->transport_revealer &&
         gtk_revealer_get_reveal_child(GTK_REVEALER(state->transport_revealer)))
{
    state->hide_controls_timer_id = g_timeout_add_seconds(2, on_hide_controls_timeout, state);
}
if (state->play_btn)
gtk_button_set_icon_name(GTK_BUTTON(state->play_btn),
playing ? "media-playback-pause-symbolic" : "media-playback-start-symbolic");
gint64 pos = gtk_media_stream_get_timestamp(state->media_stream);
gint64 dur = gtk_media_stream_get_duration(state->media_stream);
char cur_s[32], dur_s[32];
format_time_usec(pos, cur_s, sizeof(cur_s));
format_time_usec(dur, dur_s, sizeof(dur_s));
if (state->time_label)
{
g_autofree char *tstr = g_strdup_printf("%s / %s", cur_s, dur_s);
gtk_label_set_text(GTK_LABEL(state->time_label), tstr);
}
if (state->seek_scale && !state->is_seeking_ui && dur > 0)
{
double frac = CLAMP((double)pos / (double)dur, 0.0, 1.0);
gtk_range_set_value(GTK_RANGE(state->seek_scale), frac);
}
gboolean is_ended = gtk_media_stream_get_ended(state->media_stream);
        if (state->loop_enabled && (is_ended || (dur > 0 && pos >= dur - 80000)))
        {
            gtk_media_stream_seek(state->media_stream, 0);
            gtk_media_stream_set_playing(state->media_stream, TRUE);
        }
        else if (is_ended && !state->loop_enabled && state->playlist && state->playlist->len > 1)
        {
            player_step_video(state, 1);
        }
}
return G_SOURCE_CONTINUE;
}
/* --- Transport & Window Callbacks --- */
static void toggle_play_pause(PlayerState *state);

static gboolean on_hide_controls_timeout(gpointer user_data)
{
    PlayerState *state = (PlayerState *)user_data;
    if (!state)
        return G_SOURCE_REMOVE;
    state->hide_controls_timer_id = 0;
    if (state->media_stream && gtk_media_stream_get_playing(state->media_stream))
    {
        if (state->transport_revealer)
            gtk_revealer_set_reveal_child(GTK_REVEALER(state->transport_revealer), FALSE);
        if (state->video_canvas)
            gtk_widget_set_cursor_from_name(state->video_canvas, "none");
    }
    return G_SOURCE_REMOVE;
}

static void show_controls_and_schedule_hide(PlayerState *state)
{
    if (!state)
        return;
    if (state->transport_revealer)
        gtk_revealer_set_reveal_child(GTK_REVEALER(state->transport_revealer), TRUE);
    if (state->video_canvas)
        gtk_widget_set_cursor_from_name(state->video_canvas, NULL);
    if (state->hide_controls_timer_id > 0)
    {
        g_source_remove(state->hide_controls_timer_id);
        state->hide_controls_timer_id = 0;
    }
    if (state->media_stream && gtk_media_stream_get_playing(state->media_stream))
    {
        state->hide_controls_timer_id = g_timeout_add_seconds(2, on_hide_controls_timeout, state);
    }
}

static void on_stage_motion(GtkEventControllerMotion *ctrl, double x, double y, gpointer user_data)
{
    (void)ctrl;
    PlayerState *state = (PlayerState *)user_data;
    if (!state)
        return;
    if (fabs(x - state->last_mouse_x) < 2.0 && fabs(y - state->last_mouse_y) < 2.0)
        return;
    state->last_mouse_x = x;
    state->last_mouse_y = y;
    show_controls_and_schedule_hide(state);
}

static void on_stage_clicked(GtkGestureClick *gesture, int n_press, double x, double y, gpointer user_data)
{
    PlayerState *state = (PlayerState *)user_data;
    if (!state)
        return;

    GtkWidget *stage = gtk_event_controller_get_widget(GTK_EVENT_CONTROLLER(gesture));
    GtkWidget *picked = stage ? gtk_widget_pick(stage, x, y, GTK_PICK_DEFAULT) : NULL;
    if (picked && state->transport_revealer &&
        (picked == state->transport_revealer || gtk_widget_is_ancestor(picked, state->transport_revealer)))
    {
        show_controls_and_schedule_hide(state);
        return;
    }

    if (n_press == 2 && state->window)
    {
        if (gtk_window_is_fullscreen(GTK_WINDOW(state->window)))
            gtk_window_unfullscreen(GTK_WINDOW(state->window));
        else
            gtk_window_fullscreen(GTK_WINDOW(state->window));
    }
    else if (n_press == 1 && state->media_stream)
    {
        toggle_play_pause(state);
    }
    else
    {
        show_controls_and_schedule_hide(state);
    }
}

static void toggle_play_pause(PlayerState *state)
{
    if (!state || !state->media_stream)
        return;
    gboolean playing = gtk_media_stream_get_playing(state->media_stream);
    gtk_media_stream_set_playing(state->media_stream, !playing);
    show_controls_and_schedule_hide(state);
}
static void seek_relative_seconds(PlayerState *state, double delta_sec)
{
if (!state || !state->media_stream)
return;
gint64 pos = gtk_media_stream_get_timestamp(state->media_stream);
gint64 dur = gtk_media_stream_get_duration(state->media_stream);
gint64 next = pos + (gint64)(delta_sec * G_USEC_PER_SEC);
if (next < 0) next = 0;
if (dur > 0 && next > dur) next = dur;
gtk_media_stream_seek(state->media_stream, next);
}
static gboolean on_seek_change_value(GtkRange *range, GtkScrollType scroll, double value, gpointer user_data)
{
(void)range;
(void)scroll;
PlayerState *state = (PlayerState *)user_data;
if (state && state->media_stream)
{
gint64 dur = gtk_media_stream_get_duration(state->media_stream);
if (dur > 0)
{
double clamped = CLAMP(value, 0.0, 1.0);
gtk_media_stream_seek(state->media_stream, (gint64)(clamped * (double)dur));
}
}
return FALSE;
}
static void on_volume_changed(GtkRange *range, gpointer user_data)
{
PlayerState *state = (PlayerState *)user_data;
if (!state || !state->media_stream)
return;
double vol = CLAMP(gtk_range_get_value(range), 0.0, 1.0);
gtk_media_stream_set_volume(state->media_stream, vol);
gtk_media_stream_set_muted(state->media_stream, vol <= 0.001);
if (state->mute_btn)
gtk_button_set_icon_name(GTK_BUTTON(state->mute_btn),
(vol <= 0.001) ? "audio-volume-muted-symbolic" : "audio-volume-high-symbolic");
}
static void on_mute_clicked(GtkButton *btn, gpointer user_data)
{
PlayerState *state = (PlayerState *)user_data;
if (!state || !state->media_stream)
return;
gboolean muted = !gtk_media_stream_get_muted(state->media_stream);
gtk_media_stream_set_muted(state->media_stream, muted);
gtk_button_set_icon_name(btn, muted ? "audio-volume-muted-symbolic" : "audio-volume-high-symbolic");
}
static void on_open_clicked(GtkButton *btn, gpointer user_data)
{
(void)btn;
player_open_file_dialog((PlayerState *)user_data);
}
static void on_prev_clicked(GtkButton *btn, gpointer user_data)
{
(void)btn;
player_step_video((PlayerState *)user_data, -1);
}
static void on_next_clicked(GtkButton *btn, gpointer user_data)
{
(void)btn;
player_step_video((PlayerState *)user_data, 1);
}
static void on_loop_clicked(GtkButton *btn, gpointer user_data)
{
PlayerState *state = (PlayerState *)user_data;
state->loop_enabled = !state->loop_enabled;
if (state->loop_enabled)
gtk_widget_add_css_class(GTK_WIDGET(btn), "active-glow");
else
gtk_widget_remove_css_class(GTK_WIDGET(btn), "active-glow");
if (state->media_stream)
gtk_media_stream_set_loop(state->media_stream, state->loop_enabled);
}
void apply_playback_speed(PlayerState *state)
{
    if (!state || !state->media_stream)
        return;
    double rate = k_speeds[state->speed_index % (int)G_N_ELEMENTS(k_speeds)];

    GModule *mod = g_module_open("libgstplay-1.0.so.0", G_MODULE_BIND_LAZY);
    if (!mod)
        return;

    GType (*fn_get_type)(void) = NULL;
    void (*fn_set_rate)(gpointer, gdouble) = NULL;
    if (g_module_symbol(mod, "gst_play_get_type", (gpointer *)&fn_get_type) &&
        g_module_symbol(mod, "gst_play_set_rate", (gpointer *)&fn_set_rate) &&
        fn_get_type && fn_set_rate)
    {
        GType play_type = fn_get_type();
        /* GtkGstMediaFileBuiltin stores GstPlay *play right after GtkMediaFile */
        gpointer *slots = (gpointer *)((char *)state->media_stream + sizeof(GtkMediaFile));
        for (int i = 0; i < 4; i++)
        {
            gpointer cand = slots[i];
            if (cand && G_TYPE_CHECK_INSTANCE_TYPE(cand, play_type))
            {
                fn_set_rate(cand, rate);
                break;
            }
        }
    }
    g_module_close(mod);
}

static void on_speed_clicked(GtkButton *btn, gpointer user_data)
{
    PlayerState *state = (PlayerState *)user_data;
    state->speed_index = (state->speed_index + 1) % (int)G_N_ELEMENTS(k_speeds);
    gtk_button_set_label(btn, k_speed_labels[state->speed_index]);
    if (state->speed_index != 0)
        gtk_widget_add_css_class(GTK_WIDGET(btn), "active-glow");
    else
        gtk_widget_remove_css_class(GTK_WIDGET(btn), "active-glow");
    apply_playback_speed(state);
}
static void on_play_clicked(GtkButton *btn, gpointer user_data)
{
(void)btn;
toggle_play_pause((PlayerState *)user_data);
}
static void on_rw_clicked(GtkButton *btn, gpointer user_data)
{
(void)btn;
seek_relative_seconds((PlayerState *)user_data, -10.0);
}
static void on_ff_clicked(GtkButton *btn, gpointer user_data)
{
(void)btn;
seek_relative_seconds((PlayerState *)user_data, 10.0);
}
static void on_window_state_changed(GObject *obj, GParamSpec *pspec, gpointer user_data)
{
(void)pspec;
GtkWindow *win = GTK_WINDOW(obj);
GtkWidget *header = GTK_WIDGET(user_data);
gboolean is_full = gtk_window_is_maximized(win) || gtk_window_is_fullscreen(win);
if (is_full)
gtk_widget_add_css_class(header, "is-maximized");
else
gtk_widget_remove_css_class(header, "is-maximized");
gtk_widget_queue_draw(GTK_WIDGET(win));
}
static void on_min_clicked(GtkButton *btn, GtkWindow *win)
{
(void)btn;
gtk_window_minimize(win);
}
static void on_max_clicked(GtkButton *btn, GtkWindow *win)
{
(void)btn;
if (gtk_window_is_fullscreen(win))
gtk_window_unfullscreen(win);
else if (gtk_window_is_maximized(win))
gtk_window_unmaximize(win);
else
gtk_window_maximize(win);
}
static void on_close_clicked(GtkButton *btn, GtkWindow *win)
{
(void)btn;
gtk_window_close(win);
}
static gboolean on_key_pressed(GtkEventControllerKey *ctrl, guint keyval, guint keycode, GdkModifierType mods, gpointer user_data)
{
(void)ctrl;
(void)keycode;
PlayerState *state = (PlayerState *)user_data;
gboolean ctrl_held = (mods & GDK_CONTROL_MASK) != 0;
if (keyval == GDK_KEY_space || keyval == GDK_KEY_k || keyval == GDK_KEY_K)
{
toggle_play_pause(state);
return TRUE;
}
if (keyval == GDK_KEY_Left)
{
seek_relative_seconds(state, -5.0);
return TRUE;
}
if (keyval == GDK_KEY_Right)
{
seek_relative_seconds(state, 5.0);
return TRUE;
}
if (keyval == GDK_KEY_n || keyval == GDK_KEY_N || keyval == GDK_KEY_Page_Down)
{
player_step_video(state, 1);
return TRUE;
}
if (keyval == GDK_KEY_p || keyval == GDK_KEY_P || keyval == GDK_KEY_Page_Up)
{
player_step_video(state, -1);
return TRUE;
}
if (keyval == GDK_KEY_m || keyval == GDK_KEY_M)
{
if (state->mute_btn)
on_mute_clicked(GTK_BUTTON(state->mute_btn), state);
return TRUE;
}
if (keyval == GDK_KEY_f || keyval == GDK_KEY_F || keyval == GDK_KEY_F11)
{
if (gtk_window_is_fullscreen(GTK_WINDOW(state->window)))
gtk_window_unfullscreen(GTK_WINDOW(state->window));
else
gtk_window_fullscreen(GTK_WINDOW(state->window));
return TRUE;
}
if (ctrl_held && (keyval == GDK_KEY_o || keyval == GDK_KEY_O))
{
player_open_file_dialog(state);
return TRUE;
}
if (keyval == GDK_KEY_Escape)
{
if (gtk_window_is_fullscreen(GTK_WINDOW(state->window)))
{
gtk_window_unfullscreen(GTK_WINDOW(state->window));
return TRUE;
}
gtk_window_close(GTK_WINDOW(state->window));
return TRUE;
}
if (ctrl_held && (keyval == GDK_KEY_q || keyval == GDK_KEY_Q))
{
gtk_window_close(GTK_WINDOW(state->window));
return TRUE;
}
return FALSE;
}
static void on_window_destroyed(GtkWidget *widget, gpointer user_data)
{
(void)widget;
PlayerState *state = (PlayerState *)user_data;
if (state->progress_timer_id > 0)
{
g_source_remove(state->progress_timer_id);
state->progress_timer_id = 0;
}
if (state->theme_monitor)
{
g_file_monitor_cancel(state->theme_monitor);
g_clear_object(&state->theme_monitor);
}
if (state->media_stream)
{
if (state->paintable_invalidate_id > 0)
{
g_signal_handler_disconnect(state->media_stream, state->paintable_invalidate_id);
state->paintable_invalidate_id = 0;
}
gtk_media_stream_set_playing(state->media_stream, FALSE);
g_clear_object(&state->media_stream);
}
blurred_theme_clear(&state->theme);
g_clear_object(&state->dynamic_css);
g_free(state->current_file);
g_free(state->current_dir);
if (state->playlist)
g_ptr_array_free(state->playlist, TRUE);
g_free(state);
}
void activate_player_with_path(GtkApplication *app, const char *initial_path)
{
GtkCssProvider *provider = gtk_css_provider_new();
if (g_file_test("src/player.css", G_FILE_TEST_EXISTS))
gtk_css_provider_load_from_path(provider, "src/player.css");
else if (g_file_test("player.css", G_FILE_TEST_EXISTS))
gtk_css_provider_load_from_path(provider, "player.css");
else
gtk_css_provider_load_from_path(provider, DATADIR "/player.css");
gtk_style_context_add_provider_for_display(
gdk_display_get_default(),
GTK_STYLE_PROVIDER(provider),
GTK_STYLE_PROVIDER_PRIORITY_USER);
g_object_unref(provider);
PlayerState *state = g_new0(PlayerState, 1);
state->current_index = -1;
state->dynamic_css = gtk_css_provider_new();
gtk_style_context_add_provider_for_display(
gdk_display_get_default(),
GTK_STYLE_PROVIDER(state->dynamic_css),
GTK_STYLE_PROVIDER_PRIORITY_USER + 1);
blurred_theme_load(&state->theme);
state->theme_monitor = blurred_theme_watch(&state->theme, on_live_theme_changed, state);
GtkWidget *window = gtk_application_window_new(app);
gtk_window_set_title(GTK_WINDOW(window), "Blurred Player");
gtk_window_set_default_size(GTK_WINDOW(window), 1120, 720);
gtk_widget_set_size_request(window, 720, 460);
gtk_window_set_decorated(GTK_WINDOW(window), FALSE);
state->window = window;
g_signal_connect(window, "destroy", G_CALLBACK(on_window_destroyed), state);
GtkEventController *key_ctrl = gtk_event_controller_key_new();
    gtk_event_controller_set_propagation_phase(key_ctrl, GTK_PHASE_CAPTURE);
g_signal_connect(key_ctrl, "key-pressed", G_CALLBACK(on_key_pressed), state);
gtk_widget_add_controller(window, key_ctrl);
GtkWidget *overlay = gtk_overlay_new();
gtk_window_set_child(GTK_WINDOW(window), overlay);
/* Global Drag & Drop Target across the entire superellipse window */
GtkDropTarget *drop_target = gtk_drop_target_new(G_TYPE_INVALID, GDK_ACTION_COPY);
GType drop_types[] = {GDK_TYPE_FILE_LIST, G_TYPE_FILE, G_TYPE_STRING};
gtk_drop_target_set_gtypes(drop_target, drop_types, G_N_ELEMENTS(drop_types));
g_signal_connect(drop_target, "enter", G_CALLBACK(on_drop_enter), state);
g_signal_connect(drop_target, "leave", G_CALLBACK(on_drop_leave), state);
g_signal_connect(drop_target, "drop", G_CALLBACK(on_drop_received), state);
gtk_widget_add_controller(overlay, GTK_EVENT_CONTROLLER(drop_target));
/* 8-Way Border Resize Controllers */
GtkEventController *border_motion = gtk_event_controller_motion_new();
gtk_event_controller_set_propagation_phase(border_motion, GTK_PHASE_CAPTURE);
g_signal_connect(border_motion, "motion", G_CALLBACK(on_window_border_motion), window);
gtk_widget_add_controller(overlay, border_motion);
GtkGesture *border_click = gtk_gesture_click_new();
gtk_gesture_single_set_button(GTK_GESTURE_SINGLE(border_click), GDK_BUTTON_PRIMARY);
gtk_event_controller_set_propagation_phase(GTK_EVENT_CONTROLLER(border_click), GTK_PHASE_CAPTURE);
g_signal_connect(border_click, "pressed", G_CALLBACK(on_window_border_pressed), window);
gtk_widget_add_controller(overlay, GTK_EVENT_CONTROLLER(border_click));
/* Base layer: Superellipse Frosted Glass Backdrop */
GtkWidget *bg_canvas = gtk_drawing_area_new();
gtk_drawing_area_set_draw_func(GTK_DRAWING_AREA(bg_canvas), on_draw_player_squircle, state, NULL);
gtk_overlay_set_child(GTK_OVERLAY(overlay), bg_canvas);
state->bg_canvas = bg_canvas;
GtkWidget *main_vbox = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
gtk_widget_set_hexpand(main_vbox, TRUE);
gtk_widget_set_vexpand(main_vbox, TRUE);
/* Concave Frosted Header Bar */
GtkWidget *win_handle = gtk_window_handle_new();
GtkWidget *header = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 10);
gtk_widget_add_css_class(header, "player-header-bar");
gtk_window_handle_set_child(GTK_WINDOW_HANDLE(win_handle), header);
g_signal_connect(window, "notify::maximized", G_CALLBACK(on_window_state_changed), header);
g_signal_connect(window, "notify::fullscreened", G_CALLBACK(on_window_state_changed), header);
GtkWidget *open_btn = gtk_button_new_with_label("Open");
gtk_widget_add_css_class(open_btn, "player-pill-btn");
gtk_widget_set_valign(open_btn, GTK_ALIGN_CENTER);
g_signal_connect(open_btn, "clicked", G_CALLBACK(on_open_clicked), state);
GtkWidget *prev_btn = gtk_button_new_from_icon_name("go-previous-symbolic");
GtkWidget *next_btn = gtk_button_new_from_icon_name("go-next-symbolic");
gtk_widget_add_css_class(prev_btn, "player-nav-btn");
gtk_widget_add_css_class(next_btn, "player-nav-btn");
state->prev_btn = prev_btn;
state->next_btn = next_btn;
g_signal_connect(prev_btn, "clicked", G_CALLBACK(on_prev_clicked), state);
g_signal_connect(next_btn, "clicked", G_CALLBACK(on_next_clicked), state);
GtkWidget *nav_group = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 0);
gtk_widget_add_css_class(nav_group, "joined-btn-group");
gtk_widget_set_valign(nav_group, GTK_ALIGN_CENTER);
gtk_box_append(GTK_BOX(nav_group), prev_btn);
gtk_box_append(GTK_BOX(nav_group), next_btn);
GtkWidget *title_box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 1);
gtk_widget_set_hexpand(title_box, TRUE);
gtk_widget_set_halign(title_box, GTK_ALIGN_CENTER);
gtk_widget_set_valign(title_box, GTK_ALIGN_CENTER);
GtkWidget *title_lbl = gtk_label_new("Blurred Player");
gtk_widget_add_css_class(title_lbl, "player-title-label");
gtk_label_set_ellipsize(GTK_LABEL(title_lbl), PANGO_ELLIPSIZE_MIDDLE);
state->title_label = title_lbl;
GtkWidget *meta_lbl = gtk_label_new("Drop video or folder to play");
gtk_widget_add_css_class(meta_lbl, "player-meta-label");
state->meta_label = meta_lbl;
gtk_box_append(GTK_BOX(title_box), title_lbl);
gtk_box_append(GTK_BOX(title_box), meta_lbl);
GtkWidget *loop_btn = gtk_button_new_with_label("Loop");
gtk_widget_add_css_class(loop_btn, "player-pill-btn");
gtk_widget_set_valign(loop_btn, GTK_ALIGN_CENTER);
state->loop_btn = loop_btn;
g_signal_connect(loop_btn, "clicked", G_CALLBACK(on_loop_clicked), state);
GtkWidget *speed_btn = gtk_button_new_with_label("1.0x");
gtk_widget_add_css_class(speed_btn, "player-pill-btn");
gtk_widget_set_valign(speed_btn, GTK_ALIGN_CENTER);
state->speed_btn = speed_btn;
g_signal_connect(speed_btn, "clicked", G_CALLBACK(on_speed_clicked), state);
GtkWidget *min_btn = gtk_button_new_from_icon_name("window-minimize-symbolic");
GtkWidget *max_btn = gtk_button_new_from_icon_name("window-maximize-symbolic");
GtkWidget *close_btn = gtk_button_new_from_icon_name("window-close-symbolic");
gtk_widget_remove_css_class(min_btn, "circular");
gtk_widget_remove_css_class(max_btn, "circular");
gtk_widget_remove_css_class(close_btn, "circular");
gtk_widget_add_css_class(min_btn, "player-win-btn");
gtk_widget_add_css_class(max_btn, "player-win-btn");
gtk_widget_add_css_class(close_btn, "player-win-btn");
gtk_widget_set_size_request(min_btn, 28, 28);
gtk_widget_set_size_request(max_btn, 28, 28);
gtk_widget_set_size_request(close_btn, 28, 28);
g_signal_connect(min_btn, "clicked", G_CALLBACK(on_min_clicked), window);
g_signal_connect(max_btn, "clicked", G_CALLBACK(on_max_clicked), window);
g_signal_connect(close_btn, "clicked", G_CALLBACK(on_close_clicked), window);
GtkWidget *win_ctrl_group = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 4);
gtk_widget_set_valign(win_ctrl_group, GTK_ALIGN_CENTER);
gtk_widget_set_margin_start(win_ctrl_group, 8);
gtk_box_append(GTK_BOX(win_ctrl_group), min_btn);
gtk_box_append(GTK_BOX(win_ctrl_group), max_btn);
gtk_box_append(GTK_BOX(win_ctrl_group), close_btn);
gtk_box_append(GTK_BOX(header), open_btn);
gtk_box_append(GTK_BOX(header), nav_group);
gtk_box_append(GTK_BOX(header), title_box);
gtk_box_append(GTK_BOX(header), loop_btn);
gtk_box_append(GTK_BOX(header), speed_btn);
gtk_box_append(GTK_BOX(header), win_ctrl_group);
/* Video Stage + Drag-and-Drop Placeholder Overlay */
GtkWidget *stage_overlay = gtk_overlay_new();
    GtkEventController *stage_motion = gtk_event_controller_motion_new();
    g_signal_connect(stage_motion, "motion", G_CALLBACK(on_stage_motion), state);
    gtk_widget_add_controller(stage_overlay, stage_motion);
    GtkGesture *stage_click = gtk_gesture_click_new();
    g_signal_connect(stage_click, "pressed", G_CALLBACK(on_stage_clicked), state);
    gtk_widget_add_controller(stage_overlay, GTK_EVENT_CONTROLLER(stage_click));
gtk_widget_add_css_class(stage_overlay, "player-stage");
gtk_widget_set_hexpand(stage_overlay, TRUE);
gtk_widget_set_vexpand(stage_overlay, TRUE);

    GtkWidget *drop_card = gtk_box_new(GTK_ORIENTATION_VERTICAL, 8);
    gtk_widget_add_css_class(drop_card, "player-drop-card");
    gtk_widget_set_halign(drop_card, GTK_ALIGN_CENTER);
    gtk_widget_set_valign(drop_card, GTK_ALIGN_CENTER);

    GtkWidget *drop_icon = gtk_image_new_from_icon_name("video-x-generic-symbolic");
    gtk_image_set_pixel_size(GTK_IMAGE(drop_icon), 48);
    GtkWidget *drop_title = gtk_label_new("Drop a video or folder here");
    gtk_widget_add_css_class(drop_title, "player-drop-title");
    GtkWidget *drop_sub = gtk_label_new("Supports MP4, MKV, WebM, MOV, AVI  •  or click Open");
    gtk_widget_add_css_class(drop_sub, "player-drop-sub");

    gtk_box_append(GTK_BOX(drop_card), drop_icon);
    gtk_box_append(GTK_BOX(drop_card), drop_title);
    gtk_box_append(GTK_BOX(drop_card), drop_sub);
    gtk_overlay_add_overlay(GTK_OVERLAY(stage_overlay), drop_card);
    state->drop_overlay_box = drop_card;

/* Floating Frosted Transport Bar */
GtkWidget *transport = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 10);
gtk_widget_add_css_class(transport, "player-transport-bar");
GtkWidget *rw_btn = gtk_button_new_from_icon_name("media-seek-backward-symbolic");
GtkWidget *play_btn = gtk_button_new_from_icon_name("media-playback-start-symbolic");
GtkWidget *ff_btn = gtk_button_new_from_icon_name("media-seek-forward-symbolic");
gtk_widget_add_css_class(rw_btn, "player-nav-btn");
gtk_widget_add_css_class(play_btn, "player-pill-btn");
gtk_widget_add_css_class(play_btn, "active-glow");
gtk_widget_add_css_class(ff_btn, "player-nav-btn");
state->play_btn = play_btn;
g_signal_connect(rw_btn, "clicked", G_CALLBACK(on_rw_clicked), state);
g_signal_connect(play_btn, "clicked", G_CALLBACK(on_play_clicked), state);
g_signal_connect(ff_btn, "clicked", G_CALLBACK(on_ff_clicked), state);
GtkWidget *seek_scale = gtk_scale_new_with_range(GTK_ORIENTATION_HORIZONTAL, 0.0, 1.0, 0.001);
gtk_scale_set_draw_value(GTK_SCALE(seek_scale), FALSE);
gtk_widget_set_hexpand(seek_scale, TRUE);
gtk_widget_add_css_class(seek_scale, "player-slider");
g_signal_connect(seek_scale, "change-value", G_CALLBACK(on_seek_change_value), state);
state->seek_scale = seek_scale;
GtkWidget *time_lbl = gtk_label_new("00:00 / 00:00");
gtk_widget_add_css_class(time_lbl, "player-time-label");
state->time_label = time_lbl;
GtkWidget *mute_btn = gtk_button_new_from_icon_name("audio-volume-high-symbolic");
gtk_widget_add_css_class(mute_btn, "player-nav-btn");
g_signal_connect(mute_btn, "clicked", G_CALLBACK(on_mute_clicked), state);
state->mute_btn = mute_btn;
GtkWidget *vol_scale = gtk_scale_new_with_range(GTK_ORIENTATION_HORIZONTAL, 0.0, 1.0, 0.02);
gtk_scale_set_draw_value(GTK_SCALE(vol_scale), FALSE);
gtk_range_set_value(GTK_RANGE(vol_scale), 1.0);
gtk_widget_set_size_request(vol_scale, 96, -1);
gtk_widget_add_css_class(vol_scale, "player-slider");
g_signal_connect(vol_scale, "value-changed", G_CALLBACK(on_volume_changed), state);
state->volume_scale = vol_scale;
gtk_box_append(GTK_BOX(transport), rw_btn);
gtk_box_append(GTK_BOX(transport), play_btn);
gtk_box_append(GTK_BOX(transport), ff_btn);
gtk_box_append(GTK_BOX(transport), seek_scale);
gtk_box_append(GTK_BOX(transport), time_lbl);
gtk_box_append(GTK_BOX(transport), mute_btn);
gtk_box_append(GTK_BOX(transport), vol_scale);
GtkWidget *revealer = gtk_revealer_new();
gtk_revealer_set_transition_type(GTK_REVEALER(revealer), GTK_REVEALER_TRANSITION_TYPE_CROSSFADE);
gtk_revealer_set_transition_duration(GTK_REVEALER(revealer), 220);
gtk_revealer_set_reveal_child(GTK_REVEALER(revealer), TRUE);
gtk_revealer_set_child(GTK_REVEALER(revealer), transport);
gtk_widget_set_valign(revealer, GTK_ALIGN_END);
gtk_widget_set_margin_bottom(revealer, 32);
gtk_overlay_add_overlay(GTK_OVERLAY(stage_overlay), revealer);
state->transport_revealer = revealer;
gtk_box_append(GTK_BOX(main_vbox), win_handle);
gtk_box_append(GTK_BOX(main_vbox), stage_overlay);
GtkWidget *vview = create_video_viewport_widget(state);
gtk_overlay_add_overlay(GTK_OVERLAY(overlay), vview);
state->video_canvas = vview;

GtkWidget *chrome_canvas = gtk_drawing_area_new();
gtk_drawing_area_set_draw_func(GTK_DRAWING_AREA(chrome_canvas), on_draw_player_chrome, state, NULL);
gtk_widget_set_can_target(chrome_canvas, FALSE);
gtk_widget_set_hexpand(chrome_canvas, TRUE);
gtk_widget_set_vexpand(chrome_canvas, TRUE);
gtk_overlay_add_overlay(GTK_OVERLAY(overlay), chrome_canvas);

gtk_overlay_add_overlay(GTK_OVERLAY(overlay), main_vbox);
blurred_theme_apply_css(&state->theme, window, state->dynamic_css);
state->progress_timer_id = g_timeout_add(150, on_progress_tick, state);
if (initial_path)
player_load_path(state, initial_path);
gtk_window_present(GTK_WINDOW(window));
}
void activate_player(GtkApplication *app, gpointer user_data)
{
(void)user_data;
activate_player_with_path(app, NULL);
}
