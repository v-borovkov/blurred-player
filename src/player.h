#ifndef BLURRED_PLAYER_H
#define BLURRED_PLAYER_H

#include "blurred_theme.h"
#include <gtk/gtk.h>

typedef struct
{
    GtkWidget *window;
    GtkWidget *bg_canvas;
    GtkWidget *drop_overlay_box;
    GtkWidget *video_canvas;
    GtkWidget *picture_widget;
    gulong paintable_invalidate_id;
    GtkMediaStream *media_stream;

    GtkWidget *title_label;
    GtkWidget *meta_label;
    GtkWidget *prev_btn;
    GtkWidget *next_btn;
    GtkWidget *loop_btn;
    GtkWidget *speed_btn;

    GtkWidget *transport_revealer;
    GtkWidget *play_btn;
    GtkWidget *time_label;
    GtkWidget *seek_scale;
    GtkWidget *mute_btn;
    GtkWidget *volume_scale;

    GtkCssProvider *dynamic_css;
    GFileMonitor *theme_monitor;
    BlurredTheme theme;

    char *current_file;
    char *current_dir;
    GPtrArray *playlist;
    int current_index;

    gboolean is_drop_hover;
    gboolean headless_no_gst;
    gboolean loop_enabled;
    gboolean is_seeking_ui;
    int speed_index;
    guint progress_timer_id;
    guint hide_controls_timer_id;
    double last_mouse_x;
    double last_mouse_y;
} PlayerState;

void activate_player(GtkApplication *app, gpointer user_data);
void activate_player_with_path(GtkApplication *app, const char *initial_path);

/* player_squircle.c */
void player_build_squircle_path(cairo_t *cr, double x, double y, double w, double h, double rx, double ry, double n);
void on_draw_player_squircle(GtkDrawingArea *area, cairo_t *cr, int width, int height, gpointer data);
void on_draw_player_chrome(GtkDrawingArea *area, cairo_t *cr, int width, int height, gpointer data);
GtkWidget *create_video_viewport_widget(PlayerState *state);
void on_draw_video_stage(GtkDrawingArea *area, cairo_t *cr, int width, int height, gpointer data);

/* player_files.c */
gboolean is_supported_video_file(const char *path);
void player_load_path(PlayerState *state, const char *path);
void player_load_file_list(PlayerState *state, GSList *files);
void player_step_video(PlayerState *state, int delta);
void player_open_file_dialog(PlayerState *state);

/* player_ui.c */
void update_player_header_info(PlayerState *state);
void apply_playback_speed(PlayerState *state);

#endif /* BLURRED_PLAYER_H */
