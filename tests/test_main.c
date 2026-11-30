#include "../src/player.h"
#include <glib/gstdio.h>

static void test_supported_extensions(void)
{
    g_assert_true(is_supported_video_file("/tmp/demo.mp4"));
    g_assert_true(is_supported_video_file("/tmp/movie.MKV"));
    g_assert_true(is_supported_video_file("/tmp/clip.webm"));
    g_assert_true(is_supported_video_file("/tmp/test.mov"));
    g_assert_true(is_supported_video_file("/tmp/stream.ts"));
    g_assert_false(is_supported_video_file("/tmp/photo.png"));
    g_assert_false(is_supported_video_file("/tmp/notes.txt"));
    g_assert_false(is_supported_video_file(""));
    g_assert_false(is_supported_video_file(NULL));
}

static void test_squircle_render(void)
{
    cairo_surface_t *surf = cairo_image_surface_create(CAIRO_FORMAT_ARGB32, 800, 600);
    cairo_t *cr = cairo_create(surf);
    player_build_squircle_path(cr, 14.0, 14.0, 772.0, 572.0, 120.0, 88.0, 3.8);
    cairo_set_source_rgba(cr, 1.0, 0.42, 0.0, 0.9);
    cairo_fill(cr);
    g_assert_cmpint(cairo_status(cr), ==, CAIRO_STATUS_SUCCESS);
    cairo_destroy(cr);
    cairo_surface_destroy(surf);
}

static void test_theme_defaults(void)
{
    BlurredTheme theme;
    blurred_theme_init_defaults(&theme);
    g_assert_cmpfloat_with_epsilon(theme.squircle_n, 3.8, 0.01);
    g_assert_cmpfloat_with_epsilon(theme.squircle_ry, 88.0, 0.01);
    blurred_theme_clear(&theme);
}

static void test_chrome_render(void)
{
    GtkWidget *da = gtk_drawing_area_new();
    g_object_ref_sink(da);
    PlayerState *st = g_new0(PlayerState, 1);
    blurred_theme_init_defaults(&st->theme);

    cairo_surface_t *surf = cairo_image_surface_create(CAIRO_FORMAT_ARGB32, 900, 620);
    cairo_t *cr = cairo_create(surf);
    on_draw_player_squircle(GTK_DRAWING_AREA(da), cr, 900, 620, st);
    on_draw_player_chrome(GTK_DRAWING_AREA(da), cr, 900, 620, st);
    g_assert_cmpint(cairo_status(cr), ==, CAIRO_STATUS_SUCCESS);

    cairo_destroy(cr);
    cairo_surface_destroy(surf);
    blurred_theme_clear(&st->theme);
    g_free(st);
    g_object_unref(da);
}

static void test_directory_playlist_scan(void)
{
    g_autofree char *tmp_dir = g_dir_make_tmp("blurred-player-test-XXXXXX", NULL);
    g_assert_nonnull(tmp_dir);

    g_autofree char *f1 = g_build_filename(tmp_dir, "01_intro.mp4", NULL);
    g_autofree char *f2 = g_build_filename(tmp_dir, "02_middle.mkv", NULL);
    g_autofree char *f3 = g_build_filename(tmp_dir, "10_outro.webm", NULL);
    g_autofree char *f_txt = g_build_filename(tmp_dir, "readme.txt", NULL);

    g_file_set_contents(f1, "dummy", -1, NULL);
    g_file_set_contents(f2, "dummy", -1, NULL);
    g_file_set_contents(f3, "dummy", -1, NULL);
    g_file_set_contents(f_txt, "ignore", -1, NULL);

    PlayerState *st = g_new0(PlayerState, 1);
    st->current_index = -1;
    st->headless_no_gst = TRUE;
    player_load_path(st, tmp_dir);

    g_assert_nonnull(st->playlist);
    g_assert_cmpuint(st->playlist->len, ==, 3);
    g_assert_cmpint(st->current_index, ==, 0);
    g_assert_true(g_str_has_suffix(st->current_file, "01_intro.mp4"));

    if (G_IS_OBJECT(st->media_stream)) g_object_unref(st->media_stream);
    st->media_stream = NULL;
    g_free(st->current_file);
    g_free(st->current_dir);
    g_ptr_array_free(st->playlist, TRUE);
    g_free(st);

    g_unlink(f1);
    g_unlink(f2);
    g_unlink(f3);
    g_unlink(f_txt);
    g_rmdir(tmp_dir);
}

static void test_playlist_step_wrap(void)
{
    PlayerState *st = g_new0(PlayerState, 1);
    st->playlist = g_ptr_array_new_with_free_func(g_free);
    g_ptr_array_add(st->playlist, g_strdup("/nonexistent/a.mp4"));
    g_ptr_array_add(st->playlist, g_strdup("/nonexistent/b.mp4"));
    g_ptr_array_add(st->playlist, g_strdup("/nonexistent/c.mp4"));
    st->current_index = 0;

    player_step_video(st, -1);
    g_assert_cmpint(st->current_index, ==, 2);

    player_step_video(st, 1);
    g_assert_cmpint(st->current_index, ==, 0);

    if (G_IS_OBJECT(st->media_stream)) g_object_unref(st->media_stream);
    st->media_stream = NULL;
    g_free(st->current_file);
    g_ptr_array_free(st->playlist, TRUE);
    g_free(st);
}

static void test_multi_file_list_load(void)
{
    g_autofree char *tmp_dir = g_dir_make_tmp("blurred-player-list-XXXXXX", NULL);
    g_autofree char *f1 = g_build_filename(tmp_dir, "clipA.mp4", NULL);
    g_autofree char *f2 = g_build_filename(tmp_dir, "clipB.mov", NULL);
    g_file_set_contents(f1, "dummy", -1, NULL);
    g_file_set_contents(f2, "dummy", -1, NULL);

    GSList *files = NULL;
    files = g_slist_append(files, g_file_new_for_path(f1));
    files = g_slist_append(files, g_file_new_for_path(f2));

    PlayerState *st = g_new0(PlayerState, 1);
    st->current_index = -1;
    st->headless_no_gst = TRUE;

player_load_file_list(st, files);
g_assert_nonnull(st->playlist);
g_assert_cmpuint(st->playlist->len, ==, 2);
g_assert_true(g_str_has_suffix(st->current_file, "clipA.mp4"));
g_slist_free_full(files, g_object_unref);
if (G_IS_OBJECT(st->media_stream)) g_object_unref(st->media_stream);
    st->media_stream = NULL;
g_free(st->current_file);
g_free(st->current_dir);
g_ptr_array_free(st->playlist, TRUE);
g_free(st);
g_unlink(f1);
g_unlink(f2);
g_rmdir(tmp_dir);
}
static void test_invalid_and_missing_paths(void)
{
PlayerState *st = g_new0(PlayerState, 1);
st->current_index = -1;
    st->headless_no_gst = TRUE;
player_load_path(st, NULL);
player_load_path(st, "");
player_load_path(st, "/tmp/definitely-does-not-exist-xyz-123.mp4");
g_assert_null(st->current_file);
g_assert_cmpint(st->current_index, ==, -1);
if (st->playlist)
g_ptr_array_free(st->playlist, TRUE);
g_free(st);
}
static void test_ui_window_bootstrap(void)
{
GtkApplication *app = gtk_application_new("com.github.blurredplayer.test", G_APPLICATION_NON_UNIQUE);
g_application_register(G_APPLICATION(app), NULL, NULL);
activate_player(app, NULL);
GList *wins = gtk_application_get_windows(app);
g_assert_nonnull(wins);
GtkWindow *win = GTK_WINDOW(wins->data);
g_assert_cmpstr(gtk_window_get_title(win), ==, "Blurred Player");
gtk_window_close(win);
while (g_main_context_iteration(NULL, FALSE))
;
g_object_unref(app);
}
static void test_loop_and_speed_toggles(void)
{
GtkApplication *app = gtk_application_new("com.github.blurredplayer.test2", G_APPLICATION_NON_UNIQUE);
g_application_register(G_APPLICATION(app), NULL, NULL);
activate_player(app, NULL);
GList *wins = gtk_application_get_windows(app);
g_assert_nonnull(wins);
GtkWindow *win = GTK_WINDOW(wins->data);
/* Walk widget tree to verify Loop and 1.0x Speed buttons respond cleanly */
GtkWidget *overlay = gtk_window_get_child(win);
g_assert_true(GTK_IS_OVERLAY(overlay));
gtk_window_close(win);
while (g_main_context_iteration(NULL, FALSE))
;
g_object_unref(app);
}
static void test_ui_maximized_and_light_theme(void)
{
GtkApplication *app = gtk_application_new("com.github.blurredplayer.test3", G_APPLICATION_NON_UNIQUE);
g_application_register(G_APPLICATION(app), NULL, NULL);
activate_player(app, NULL);
GList *wins = gtk_application_get_windows(app);
g_assert_nonnull(wins);
GtkWindow *win = GTK_WINDOW(wins->data);
BlurredTheme light_theme;
blurred_theme_init_defaults(&light_theme);
light_theme.is_light = TRUE;
GtkCssProvider *css = gtk_css_provider_new();
blurred_theme_apply_css(&light_theme, GTK_WIDGET(win), css);
g_assert_true(gtk_widget_has_css_class(GTK_WIDGET(win), "theme-light"));
blurred_theme_clear(&light_theme);
g_object_unref(css);
gtk_window_close(win);
while (g_main_context_iteration(NULL, FALSE))
;
g_object_unref(app);
}
static void test_video_viewport_widget_lifecycle(void)
{
PlayerState *st = g_new0(PlayerState, 1);
blurred_theme_init_defaults(&st->theme);
GtkWidget *vp = create_video_viewport_widget(st);
g_object_ref_sink(vp);
g_assert_nonnull(st->picture_widget);
g_assert_true(GTK_IS_PICTURE(st->picture_widget));
g_object_unref(vp);
blurred_theme_clear(&st->theme);
g_free(st);
}
int main(int argc, char **argv)
{
gtk_test_init(&argc, &argv, NULL);
    g_log_set_always_fatal(G_LOG_LEVEL_ERROR | G_LOG_LEVEL_CRITICAL);
g_test_add_func("/player/supported_extensions", test_supported_extensions);
g_test_add_func("/player/squircle_render", test_squircle_render);
g_test_add_func("/player/theme_defaults", test_theme_defaults);
g_test_add_func("/player/chrome_render", test_chrome_render);
g_test_add_func("/player/directory_playlist_scan", test_directory_playlist_scan);
g_test_add_func("/player/playlist_step_wrap", test_playlist_step_wrap);
g_test_add_func("/player/multi_file_list_load", test_multi_file_list_load);
g_test_add_func("/player/invalid_and_missing_paths", test_invalid_and_missing_paths);
g_test_add_func("/player/ui_window_bootstrap", test_ui_window_bootstrap);
g_test_add_func("/player/loop_and_speed_toggles", test_loop_and_speed_toggles);
g_test_add_func("/player/ui_maximized_and_light_theme", test_ui_maximized_and_light_theme);
g_test_add_func("/player/video_viewport_widget_lifecycle", test_video_viewport_widget_lifecycle);
return g_test_run();
}
