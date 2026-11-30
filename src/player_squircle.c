#include "player.h"
#include <math.h>

void player_build_squircle_path(cairo_t *cr, double x, double y, double w, double h, double rx, double ry, double n)
{
    if (rx > w / 2.0) rx = w / 2.0;
    if (ry > h / 2.0) ry = h / 2.0;

    const int steps = 240;
    const double exp_val = 2.0 / n;

    double cx_tr = x + w - rx, cy_tr = y + ry;
    double cx_br = x + w - rx, cy_br = y + h - ry;
    double cx_bl = x + rx, cy_bl = y + h - ry;
    double cx_tl = x + rx, cy_tl = y + ry;

    cairo_new_sub_path(cr);

    for (int i = 0; i <= steps; i++)
    {
        double t = -G_PI_2 + (G_PI_2 * i) / steps;
        double cos_t = cos(t), sin_t = sin(t);
        double px = cx_tr + rx * copysign(pow(fabs(cos_t), exp_val), cos_t);
        double py = cy_tr + ry * copysign(pow(fabs(sin_t), exp_val), sin_t);
        if (i == 0) cairo_move_to(cr, px, py);
        else cairo_line_to(cr, px, py);
    }
    for (int i = 0; i <= steps; i++)
    {
        double t = (G_PI_2 * i) / steps;
        double cos_t = cos(t), sin_t = sin(t);
        cairo_line_to(cr,
                      cx_br + rx * copysign(pow(fabs(cos_t), exp_val), cos_t),
                      cy_br + ry * copysign(pow(fabs(sin_t), exp_val), sin_t));
    }
    for (int i = 0; i <= steps; i++)
    {
        double t = G_PI_2 + (G_PI_2 * i) / steps;
        double cos_t = cos(t), sin_t = sin(t);
        cairo_line_to(cr,
                      cx_bl + rx * copysign(pow(fabs(cos_t), exp_val), cos_t),
                      cy_bl + ry * copysign(pow(fabs(sin_t), exp_val), sin_t));
    }
    for (int i = 0; i <= steps; i++)
    {
        double t = G_PI + (G_PI_2 * i) / steps;
        double cos_t = cos(t), sin_t = sin(t);
        cairo_line_to(cr,
                      cx_tl + rx * copysign(pow(fabs(cos_t), exp_val), cos_t),
                      cy_tl + ry * copysign(pow(fabs(sin_t), exp_val), sin_t));
    }

    cairo_close_path(cr);
}

static void cairo_concave_header_path(cairo_t *cr, double x, double y, double w, double h_center, double dip)
{
    double y_bottom = y + h_center;
    double y_tip = y + h_center + dip;
    double curve_w = 46.0;

    cairo_new_sub_path(cr);
    cairo_move_to(cr, x, y);
    cairo_line_to(cr, x + w, y);
    cairo_line_to(cr, x + w, y_tip);
    cairo_curve_to(cr, x + w, y_bottom, x + w - curve_w * 0.45, y_bottom, x + w - curve_w, y_bottom);
    cairo_line_to(cr, x + curve_w, y_bottom);
    cairo_curve_to(cr, x + curve_w * 0.45, y_bottom, x, y_bottom, x, y_tip);
    cairo_close_path(cr);
}

/* Layer 1: Shadow + Frosted Glass Base */
void on_draw_player_squircle(GtkDrawingArea *area, cairo_t *cr, int width, int height, gpointer data)
{
    PlayerState *state = (PlayerState *)data;
    if (width <= 0 || height <= 0)
        return;

    GtkWidget *toplevel = gtk_widget_get_ancestor(GTK_WIDGET(area), GTK_TYPE_WINDOW);
    gboolean is_full = (toplevel && GTK_IS_WINDOW(toplevel))
                           ? (gtk_window_is_maximized(GTK_WINDOW(toplevel)) ||
                              gtk_window_is_fullscreen(GTK_WINDOW(toplevel)))
                           : FALSE;

    const BlurredTheme *theme = state ? &state->theme : NULL;
    gboolean light = theme ? theme->is_light : FALSE;
    double alpha = (theme && !theme->blur_enabled) ? 0.94 : (theme ? theme->glass_opacity : 0.48);

    double pad = is_full ? 0.0 : 14.0;
    double x = pad, y = pad;
    double w = (double)width - pad * 2.0;
    double h = (double)height - pad * 2.0;
    if (w <= 0 || h <= 0)
        return;

    double n_outer = theme ? theme->squircle_n : 3.8;
    double rx_outer = is_full ? 0.0 : (w * (theme ? theme->squircle_rx_ratio : 0.41));
    double ry_outer = is_full ? 0.0 : (theme ? theme->squircle_ry : 88.0);

    cairo_set_antialias(cr, CAIRO_ANTIALIAS_BEST);
    cairo_save(cr);
    cairo_set_operator(cr, CAIRO_OPERATOR_CLEAR);
    cairo_paint(cr);
    cairo_restore(cr);

    gboolean sh_on = theme ? theme->shadow_enabled : TRUE;
    double sh_mult = theme ? theme->shadow_intensity : 1.0;
    if (!is_full && sh_on && sh_mult > 0.01)
    {
        for (int i = 14; i >= 1; i--)
        {
            double spread = (double)i * 0.95;
            double y_off = (double)i * 0.35;
            double a = (0.008 + (14.0 - i) * 0.0022) * sh_mult;
            cairo_save(cr);
            player_build_squircle_path(cr, x - spread, y - spread + y_off,
                                       w + spread * 2.0, h + spread * 2.0,
                                       rx_outer + spread, ry_outer + spread, n_outer);
            cairo_set_source_rgba(cr, 10.0 / 255.0, 14.0 / 255.0, 22.0 / 255.0, a);
            cairo_fill(cr);
            cairo_restore(cr);
        }
    }

    cairo_save(cr);
    player_build_squircle_path(cr, x + 1.2, y + 1.2, w - 2.4, h - 2.4, rx_outer, ry_outer, n_outer);
    cairo_clip(cr);

    cairo_pattern_t *bg_grad = cairo_pattern_create_linear(x, y, x + w, y + h);
    if (light)
    {
        cairo_pattern_add_color_stop_rgba(bg_grad, 0.00, 0.95, 0.96, 0.98, MIN(0.96, alpha + 0.24));
        cairo_pattern_add_color_stop_rgba(bg_grad, 0.50, 0.90, 0.92, 0.96, MIN(0.96, alpha + 0.22));
        cairo_pattern_add_color_stop_rgba(bg_grad, 1.00, 0.85, 0.88, 0.93, MIN(0.96, alpha + 0.26));
    }
    else
    {
        cairo_pattern_add_color_stop_rgba(bg_grad, 0.00, 34.0 / 255.0, 38.0 / 255.0, 50.0 / 255.0, alpha);
        cairo_pattern_add_color_stop_rgba(bg_grad, 0.50, 22.0 / 255.0, 25.0 / 255.0, 34.0 / 255.0, alpha);
        cairo_pattern_add_color_stop_rgba(bg_grad, 1.00, 14.0 / 255.0, 17.0 / 255.0, 24.0 / 255.0, MIN(0.98, alpha + 0.04));
    }
    cairo_set_source(cr, bg_grad);
    cairo_paint(cr);
    cairo_pattern_destroy(bg_grad);
    cairo_restore(cr);
}

/* Layer 3 (Above Video): Frosted Concave Header Bar + 2px Glowing Accent Rim */
void on_draw_player_chrome(GtkDrawingArea *area, cairo_t *cr, int width, int height, gpointer data)
{
    PlayerState *state = (PlayerState *)data;
    if (width <= 0 || height <= 0)
        return;

    GtkWidget *toplevel = gtk_widget_get_ancestor(GTK_WIDGET(area), GTK_TYPE_WINDOW);
    gboolean is_full = (toplevel && GTK_IS_WINDOW(toplevel))
                           ? (gtk_window_is_maximized(GTK_WINDOW(toplevel)) ||
                              gtk_window_is_fullscreen(GTK_WINDOW(toplevel)))
                           : FALSE;

    const BlurredTheme *theme = state ? &state->theme : NULL;
    gboolean light = theme ? theme->is_light : FALSE;

    double pad = is_full ? 0.0 : 14.0;
    double x = pad, y = pad;
    double w = (double)width - pad * 2.0;
    double h = (double)height - pad * 2.0;
    if (w <= 0 || h <= 0)
        return;

    double n_outer = theme ? theme->squircle_n : 3.8;
    double rx_outer = is_full ? 0.0 : (w * (theme ? theme->squircle_rx_ratio : 0.41));
    double ry_outer = is_full ? 0.0 : (theme ? theme->squircle_ry : 88.0);

    GdkRGBA c0 = theme ? theme->accent_start : (GdkRGBA){1.0, 0.72, 0.34, 0.92};
    GdkRGBA c1 = theme ? theme->accent_mid : (GdkRGBA){1.0, 0.42, 0.00, 0.95};
    GdkRGBA c2 = theme ? theme->accent_end : (GdkRGBA){0.82, 0.25, 0.00, 0.90};

    cairo_set_antialias(cr, CAIRO_ANTIALIAS_BEST);

    cairo_save(cr);
    player_build_squircle_path(cr, x + 1.2, y + 1.2, w - 2.4, h - 2.4, rx_outer, ry_outer, n_outer);
    cairo_clip(cr);

    double hdr_center_h = 68.0;
    double hdr_ear_dip = 26.0;

    for (int i = 16; i >= 1; i--)
    {
        cairo_save(cr);
        cairo_concave_header_path(cr, x, y + i * 1.25, w, hdr_center_h, hdr_ear_dip);
        double a = 0.012 + (16.0 - i) * 0.0026;
        cairo_set_source_rgba(cr, 0.0, 0.0, 0.0, light ? (a * 0.45) : a);
        cairo_fill(cr);
        cairo_restore(cr);
    }

    cairo_pattern_t *frosted_hdr_grad = cairo_pattern_create_linear(x, y, x, y + hdr_center_h + hdr_ear_dip);
    if (light)
    {
        cairo_pattern_add_color_stop_rgba(frosted_hdr_grad, 0.00, 0.99, 0.99, 1.00, 0.90);
        cairo_pattern_add_color_stop_rgba(frosted_hdr_grad, 0.50, 0.94, 0.96, 0.98, 0.86);
        cairo_pattern_add_color_stop_rgba(frosted_hdr_grad, 1.00, 0.88, 0.90, 0.95, 0.82);
    }
    else
    {
        cairo_pattern_add_color_stop_rgba(frosted_hdr_grad, 0.00, 86.0 / 255.0, 94.0 / 255.0, 112.0 / 255.0, 0.82);
        cairo_pattern_add_color_stop_rgba(frosted_hdr_grad, 0.45, 70.0 / 255.0, 77.0 / 255.0, 93.0 / 255.0, 0.78);
        cairo_pattern_add_color_stop_rgba(frosted_hdr_grad, 0.90, 56.0 / 255.0, 62.0 / 255.0, 76.0 / 255.0, 0.74);
        cairo_pattern_add_color_stop_rgba(frosted_hdr_grad, 1.00, 48.0 / 255.0, 53.0 / 255.0, 66.0 / 255.0, 0.72);
    }

    cairo_concave_header_path(cr, x, y, w, hdr_center_h, hdr_ear_dip);
    cairo_set_source(cr, frosted_hdr_grad);
    cairo_fill_preserve(cr);
    cairo_pattern_destroy(frosted_hdr_grad);

    cairo_set_source_rgba(cr, light ? 0.55 : 0.65, light ? 0.60 : 0.70, light ? 0.70 : 0.80, 0.48);
    cairo_set_line_width(cr, 1.3);
    cairo_stroke(cr);

    cairo_save(cr);
    cairo_concave_header_path(cr, x, y, w, hdr_center_h, hdr_ear_dip);
    cairo_clip(cr);
    player_build_squircle_path(cr, x + 1.2, y + 1.2, w - 2.4, h - 2.4, rx_outer, ry_outer, n_outer);
    cairo_set_source_rgba(cr, 1.0, 1.0, 1.0, light ? 0.75 : 0.34);
    cairo_set_line_width(cr, 1.6);
    cairo_stroke(cr);
    cairo_restore(cr);

    cairo_restore(cr);

    if (!is_full)
    {
        cairo_save(cr);
        player_build_squircle_path(cr, x + 1.0, y + 1.0, w - 2.0, h - 2.0, rx_outer, ry_outer, n_outer);

        cairo_pattern_t *rim_grad = cairo_pattern_create_linear(x, y, x + w, y + h);
        cairo_pattern_add_color_stop_rgba(rim_grad, 0.0, c0.red, c0.green, c0.blue, 0.95);
        cairo_pattern_add_color_stop_rgba(rim_grad, 0.5, c1.red, c1.green, c1.blue, 0.98);
        cairo_pattern_add_color_stop_rgba(rim_grad, 1.0, c2.red, c2.green, c2.blue, 0.92);

        cairo_set_source(cr, rim_grad);

cairo_set_line_width(cr, (state && state->is_drop_hover) ? 3.5 : 2.0);
cairo_stroke(cr);
cairo_pattern_destroy(rim_grad);
cairo_restore(cr);
}
}
/* Layer 2: Superellipse-Clipped Container wrapping native GtkPicture */
typedef struct
{
    GtkWidget parent_instance;
    PlayerState *state;
    GtkWidget *child;
} BlurredVideoView;

typedef struct
{
    GtkWidgetClass parent_class;
} BlurredVideoViewClass;

G_DEFINE_TYPE(BlurredVideoView, blurred_video_view, GTK_TYPE_WIDGET)

static GskPath *build_gsk_squircle_path(double x, double y, double w, double h, double rx, double ry, double n)
{
    if (rx > w / 2.0) rx = w / 2.0;
    if (ry > h / 2.0) ry = h / 2.0;

    GskPathBuilder *pb = gsk_path_builder_new();
    const int steps = 180;
    const double exp_val = 2.0 / n;

    double cx_tr = x + w - rx, cy_tr = y + ry;
    double cx_br = x + w - rx, cy_br = y + h - ry;
    double cx_bl = x + rx, cy_bl = y + h - ry;
    double cx_tl = x + rx, cy_tl = y + ry;

    for (int i = 0; i <= steps; i++)
    {
        double t = -G_PI_2 + (G_PI_2 * i) / steps;
        double cos_t = cos(t), sin_t = sin(t);
        float px = (float)(cx_tr + rx * copysign(pow(fabs(cos_t), exp_val), cos_t));
        float py = (float)(cy_tr + ry * copysign(pow(fabs(sin_t), exp_val), sin_t));
        if (i == 0) gsk_path_builder_move_to(pb, px, py);
        else gsk_path_builder_line_to(pb, px, py);
    }
    for (int i = 0; i <= steps; i++)
    {
        double t = (G_PI_2 * i) / steps;
        double cos_t = cos(t), sin_t = sin(t);
        gsk_path_builder_line_to(pb,
            (float)(cx_br + rx * copysign(pow(fabs(cos_t), exp_val), cos_t)),
            (float)(cy_br + ry * copysign(pow(fabs(sin_t), exp_val), sin_t)));
    }
    for (int i = 0; i <= steps; i++)
    {
        double t = G_PI_2 + (G_PI_2 * i) / steps;
        double cos_t = cos(t), sin_t = sin(t);
        gsk_path_builder_line_to(pb,
            (float)(cx_bl + rx * copysign(pow(fabs(cos_t), exp_val), cos_t)),
            (float)(cy_bl + ry * copysign(pow(fabs(sin_t), exp_val), sin_t)));
    }
    for (int i = 0; i <= steps; i++)
    {
        double t = G_PI + (G_PI_2 * i) / steps;
        double cos_t = cos(t), sin_t = sin(t);
        gsk_path_builder_line_to(pb,
            (float)(cx_tl + rx * copysign(pow(fabs(cos_t), exp_val), cos_t)),
            (float)(cy_tl + ry * copysign(pow(fabs(sin_t), exp_val), sin_t)));
    }
    gsk_path_builder_close(pb);
    return gsk_path_builder_free_to_path(pb);
}

static void blurred_video_view_snapshot(GtkWidget *widget, GtkSnapshot *snapshot)
{
    BlurredVideoView *self = (BlurredVideoView *)widget;
    PlayerState *state = self->state;
    int width = gtk_widget_get_width(widget);
    int height = gtk_widget_get_height(widget);
    if (!state || !state->media_stream || !self->child || width <= 0 || height <= 0)
        return;

    GtkWidget *toplevel = gtk_widget_get_ancestor(widget, GTK_TYPE_WINDOW);
    gboolean is_full = (toplevel && GTK_IS_WINDOW(toplevel))
                           ? (gtk_window_is_maximized(GTK_WINDOW(toplevel)) ||
                              gtk_window_is_fullscreen(GTK_WINDOW(toplevel)))
                           : FALSE;

    const BlurredTheme *theme = &state->theme;
    double pad = is_full ? 0.0 : 14.0;
    double x = pad + 1.5;
    double y = pad + 1.5;
    double w = (double)width - (pad + 1.5) * 2.0;
    double h = (double)height - (pad + 1.5) * 2.0;
    if (w <= 0 || h <= 0)
        return;

    double rx_outer = is_full ? 0.0 : (((double)width - pad * 2.0) * theme->squircle_rx_ratio);
    double ry_outer = is_full ? 0.0 : theme->squircle_ry;

    GskPath *clip_path = build_gsk_squircle_path(x, y, w, h, rx_outer, ry_outer, theme->squircle_n);
    gtk_snapshot_push_fill(snapshot, clip_path, GSK_FILL_RULE_WINDING);
    gsk_path_unref(clip_path);

    gtk_widget_snapshot_child(widget, self->child, snapshot);

    gtk_snapshot_pop(snapshot);
}

static void blurred_video_view_dispose(GObject *obj)
{
    BlurredVideoView *self = (BlurredVideoView *)obj;
    g_clear_pointer(&self->child, gtk_widget_unparent);
    G_OBJECT_CLASS(blurred_video_view_parent_class)->dispose(obj);
}

static void blurred_video_view_class_init(BlurredVideoViewClass *klass)
{
    G_OBJECT_CLASS(klass)->dispose = blurred_video_view_dispose;
    GTK_WIDGET_CLASS(klass)->snapshot = blurred_video_view_snapshot;
    gtk_widget_class_set_layout_manager_type(GTK_WIDGET_CLASS(klass), GTK_TYPE_BIN_LAYOUT);
}

static void blurred_video_view_init(BlurredVideoView *self)
{
    (void)self;
}

GtkWidget *create_video_viewport_widget(PlayerState *state)
{
    BlurredVideoView *w = g_object_new(blurred_video_view_get_type(), NULL);
    w->state = state;
    gtk_widget_set_hexpand(GTK_WIDGET(w), TRUE);
    gtk_widget_set_vexpand(GTK_WIDGET(w), TRUE);
    gtk_widget_set_can_target(GTK_WIDGET(w), FALSE);

    GtkWidget *pic = gtk_picture_new();
    gtk_picture_set_content_fit(GTK_PICTURE(pic), GTK_CONTENT_FIT_CONTAIN);
    gtk_picture_set_can_shrink(GTK_PICTURE(pic), TRUE);
    gtk_widget_set_hexpand(pic, TRUE);
    gtk_widget_set_vexpand(pic, TRUE);
    gtk_widget_set_margin_start(pic, 15);
    gtk_widget_set_margin_end(pic, 15);
    gtk_widget_set_margin_top(pic, 68);
    gtk_widget_set_margin_bottom(pic, 15);
    gtk_widget_set_parent(pic, GTK_WIDGET(w));
    w->child = pic;
    if (state)
        state->picture_widget = pic;

    return GTK_WIDGET(w);
}
