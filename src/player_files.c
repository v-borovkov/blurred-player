#include "player.h"
#include <string.h>
gboolean is_supported_video_file(const char *path)
{
if (!path || *path == '\0')
return FALSE;
g_autofree char *lower = g_ascii_strdown(path, -1);
static const char *exts[] = {
".mp4", ".mkv", ".webm", ".mov", ".avi", ".m4v",
".flv", ".wmv", ".ogv", ".ogg", ".ts", ".m2ts", ".3gp", ".mpg", ".mpeg"
};
for (size_t i = 0; i < G_N_ELEMENTS(exts); i++)
{
if (g_str_has_suffix(lower, exts[i]))
return TRUE;
}
return FALSE;
}
static int compare_natural_paths(gconstpointer a, gconstpointer b)
{
const char *pa = *(const char *const *)a;
const char *pb = *(const char *const *)b;
g_autofree char *ka = g_utf8_collate_key_for_filename(pa, -1);
g_autofree char *kb = g_utf8_collate_key_for_filename(pb, -1);
return g_strcmp0(ka, kb);
}
static void collect_videos_in_dir(const char *dir_path, GPtrArray *out_list)
{
if (!dir_path || !out_list)
return;
GDir *dir = g_dir_open(dir_path, 0, NULL);
if (!dir)
return;
const char *name = NULL;
while ((name = g_dir_read_name(dir)) != NULL)
{
if (name[0] == '.')
continue;
char *full = g_build_filename(dir_path, name, NULL);
if (g_file_test(full, G_FILE_TEST_IS_REGULAR) && is_supported_video_file(full))
g_ptr_array_add(out_list, full);
else
g_free(full);
}
g_dir_close(dir);
}
static void play_current_index(PlayerState *state)
{
if (!state || !state->playlist || state->playlist->len == 0)
return;
if (state->current_index < 0)
state->current_index = 0;
if ((guint)state->current_index >= state->playlist->len)
state->current_index = (int)state->playlist->len - 1;
const char *target = g_ptr_array_index(state->playlist, (guint)state->current_index);
g_free(state->current_file);
state->current_file = g_strdup(target);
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

    GtkMediaStream *ms = (!state->headless_no_gst && g_file_test(state->current_file, G_FILE_TEST_EXISTS))
                             ? gtk_media_file_new_for_filename(state->current_file)
                             : NULL;
    if (ms)
    {
        state->media_stream = g_object_ref_sink(ms);
        if (state->picture_widget)
            gtk_picture_set_paintable(GTK_PICTURE(state->picture_widget), GDK_PAINTABLE(ms));
        double vol = state->volume_scale ? gtk_range_get_value(GTK_RANGE(state->volume_scale)) : 1.0;
        gtk_media_stream_set_volume(state->media_stream, vol);
        gtk_media_stream_set_loop(state->media_stream, state->loop_enabled);
        apply_playback_speed(state);
        gtk_media_stream_set_playing(state->media_stream, TRUE);
    }

    if (state->drop_overlay_box)
gtk_widget_set_visible(state->drop_overlay_box, FALSE);
update_player_header_info(state);
}
void player_load_path(PlayerState *state, const char *path)
{
if (!state || !path || *path == '\0')
return;
g_autofree char *abs_path = g_canonicalize_filename(path, NULL);
if (!g_file_test(abs_path, G_FILE_TEST_EXISTS))
return;
if (!state->playlist)
state->playlist = g_ptr_array_new_with_free_func(g_free);
else
g_ptr_array_set_size(state->playlist, 0);
if (g_file_test(abs_path, G_FILE_TEST_IS_DIR))
{
g_free(state->current_dir);
state->current_dir = g_strdup(abs_path);
collect_videos_in_dir(abs_path, state->playlist);
g_ptr_array_sort(state->playlist, compare_natural_paths);
state->current_index = 0;
if (state->playlist->len > 0)
play_current_index(state);
return;
}
if (!is_supported_video_file(abs_path))
return;
g_free(state->current_dir);
state->current_dir = g_path_get_dirname(abs_path);
collect_videos_in_dir(state->current_dir, state->playlist);
g_ptr_array_sort(state->playlist, compare_natural_paths);
state->current_index = 0;
for (guint i = 0; i < state->playlist->len; i++)
{
const char *cand = g_ptr_array_index(state->playlist, i);
if (g_strcmp0(cand, abs_path) == 0)
{
state->current_index = (int)i;
break;
}
}
if (state->playlist->len == 0)
{
g_ptr_array_add(state->playlist, g_strdup(abs_path));
state->current_index = 0;
}
play_current_index(state);
}
void player_load_file_list(PlayerState *state, GSList *files)
{
if (!state || !files)
return;
/* Single file or directory uses full sibling-directory discovery */
if (!files->next && G_IS_FILE(files->data))
{
g_autofree char *p = g_file_get_path(G_FILE(files->data));
if (p)
player_load_path(state, p);
return;
}
/* Multi-file drop builds a custom ordered playlist */
if (!state->playlist)
state->playlist = g_ptr_array_new_with_free_func(g_free);
else
g_ptr_array_set_size(state->playlist, 0);
for (GSList *l = files; l != NULL; l = l->next)
{
if (!G_IS_FILE(l->data))
continue;
char *p = g_file_get_path(G_FILE(l->data));
if (!p)
continue;
if (g_file_test(p, G_FILE_TEST_IS_DIR))
collect_videos_in_dir(p, state->playlist);
else if (is_supported_video_file(p))
g_ptr_array_add(state->playlist, g_strdup(p));
g_free(p);
}
if (state->playlist->len > 0)
{
state->current_index = 0;
play_current_index(state);
}
}
void player_step_video(PlayerState *state, int delta)
{
if (!state || !state->playlist || state->playlist->len == 0)
return;
int total = (int)state->playlist->len;
int next = (state->current_index + delta) % total;
if (next < 0)
next += total;
state->current_index = next;
play_current_index(state);
}
static void on_file_dialog_done(GObject *source, GAsyncResult *res, gpointer user_data)
{
PlayerState *state = (PlayerState *)user_data;
g_autoptr(GFile) file = gtk_file_dialog_open_finish(GTK_FILE_DIALOG(source), res, NULL);
if (file)
{
g_autofree char *path = g_file_get_path(file);
if (path)
player_load_path(state, path);
}
}
void player_open_file_dialog(PlayerState *state)
{
if (!state || !state->window)
return;
g_autoptr(GtkFileDialog) dlg = gtk_file_dialog_new();
gtk_file_dialog_set_title(dlg, "Open Video");
g_autoptr(GtkFileFilter) filter = gtk_file_filter_new();
gtk_file_filter_set_name(filter, "Video Files");
gtk_file_filter_add_mime_type(filter, "video/*");
g_autoptr(GListStore) filters = g_list_store_new(GTK_TYPE_FILE_FILTER);
g_list_store_append(filters, filter);
gtk_file_dialog_set_filters(dlg, G_LIST_MODEL(filters));
gtk_file_dialog_open(dlg, GTK_WINDOW(state->window), NULL, on_file_dialog_done, state);
}
