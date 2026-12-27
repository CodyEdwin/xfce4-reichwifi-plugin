#include "wifi-widgets.h"

#include <math.h>

#include "wifi-model.h"

/* ------------------------------------------------------------------------- */
/* Backdrop                                                                  */
/* ------------------------------------------------------------------------- */

struct _ReichwifiBackdrop {
    GtkDrawingArea parent_instance;
};

G_DEFINE_TYPE(ReichwifiBackdrop, reichwifi_backdrop, GTK_TYPE_DRAWING_AREA)

static void
draw_corner_brackets(cairo_t *cr, double width, double height)
{
    const double inset = 5.0;
    const double length = 11.0;

    cairo_set_source_rgba(cr, 0.21, 0.84, 0.96, 0.55);
    cairo_set_line_width(cr, 1.5);
    cairo_set_line_cap(cr, CAIRO_LINE_CAP_SQUARE);

    cairo_move_to(cr, inset, inset + length);
    cairo_line_to(cr, inset, inset);
    cairo_line_to(cr, inset + length, inset);

    cairo_move_to(cr, width - inset - length, inset);
    cairo_line_to(cr, width - inset, inset);
    cairo_line_to(cr, width - inset, inset + length);

    cairo_move_to(cr, width - inset, height - inset - length);
    cairo_line_to(cr, width - inset, height - inset);
    cairo_line_to(cr, width - inset - length, height - inset);

    cairo_move_to(cr, inset + length, height - inset);
    cairo_line_to(cr, inset, height - inset);
    cairo_line_to(cr, inset, height - inset - length);

    cairo_stroke(cr);
}

static void
draw_grid(cairo_t *cr, double width, double height)
{
    const double step = 28.0;

    for (int i = 0; i <= (int) (width / step); i++) {
        const double x = floor(i * step) + 0.5;
        const gboolean major = (i % 4) == 0;

        cairo_set_source_rgba(cr, 0.24, 0.62, 0.82, major ? 0.075 : 0.035);
        cairo_set_line_width(cr, 1.0);
        cairo_move_to(cr, x, 0.0);
        cairo_line_to(cr, x, height);
        cairo_stroke(cr);
    }
    for (int i = 0; i <= (int) (height / step); i++) {
        const double y = floor(i * step) + 0.5;
        const gboolean major = (i % 4) == 0;

        cairo_set_source_rgba(cr, 0.24, 0.62, 0.82, major ? 0.075 : 0.035);
        cairo_set_line_width(cr, 1.0);
        cairo_move_to(cr, 0.0, y);
        cairo_line_to(cr, width, y);
        cairo_stroke(cr);
    }
}

static void
draw_glow(cairo_t *cr, double cx, double cy, double radius,
          double red, double green, double blue, double alpha)
{
    cairo_pattern_t *pattern = cairo_pattern_create_radial(cx, cy, 0.0, cx, cy, radius);

    cairo_pattern_add_color_stop_rgba(pattern, 0.0, red, green, blue, alpha);
    cairo_pattern_add_color_stop_rgba(pattern, 1.0, red, green, blue, 0.0);
    cairo_set_source(cr, pattern);
    cairo_paint(cr);
    cairo_pattern_destroy(pattern);
}

static gboolean
backdrop_draw(GtkWidget *widget, cairo_t *cr)
{
    const double width = gtk_widget_get_allocated_width(widget);
    const double height = gtk_widget_get_allocated_height(widget);

    cairo_set_source_rgb(cr, 7.0 / 255.0, 10.0 / 255.0, 15.0 / 255.0);
    cairo_paint(cr);

    cairo_pattern_t *shade = cairo_pattern_create_linear(0.0, 0.0, width, height);
    cairo_pattern_add_color_stop_rgb(shade, 0.0, 11.0 / 255.0, 21.0 / 255.0, 35.0 / 255.0);
    cairo_pattern_add_color_stop_rgb(shade, 0.55, 7.0 / 255.0, 10.0 / 255.0, 15.0 / 255.0);
    cairo_pattern_add_color_stop_rgb(shade, 1.0, 10.0 / 255.0, 8.0 / 255.0, 18.0 / 255.0);
    cairo_set_source(cr, shade);
    cairo_paint(cr);
    cairo_pattern_destroy(shade);

    draw_glow(cr, width * 0.94, 0.0, width * 0.55, 1.0, 0.27, 0.78, 0.085);
    draw_glow(cr, 0.0, height * 0.96, width * 0.62, 0.21, 0.84, 0.96, 0.07);
    draw_grid(cr, width, height);
    draw_corner_brackets(cr, width, height);
    return TRUE;
}

static void
reichwifi_backdrop_class_init(ReichwifiBackdropClass *klass)
{
    GtkWidgetClass *widget_class = GTK_WIDGET_CLASS(klass);

    widget_class->draw = backdrop_draw;
}

static void
reichwifi_backdrop_init(ReichwifiBackdrop *self)
{
    (void) self;
}

GtkWidget *
reichwifi_backdrop_new(void)
{
    GtkWidget *area = g_object_new(REICHWIFI_TYPE_BACKDROP, NULL);

    gtk_widget_set_hexpand(area, TRUE);
    gtk_widget_set_vexpand(area, TRUE);
    return area;
}

/* ------------------------------------------------------------------------- */
/* Signal bars                                                               */
/* ------------------------------------------------------------------------- */

struct _ReichwifiSignalBars {
    GtkDrawingArea parent_instance;
    guint8 strength;
    GdkRGBA color;
};

G_DEFINE_TYPE(ReichwifiSignalBars, reichwifi_signal_bars, GTK_TYPE_DRAWING_AREA)

static void
rounded_rectangle(cairo_t *cr, double x, double y, double width, double height,
                  double radius)
{
    const double r = MIN(radius, MIN(width, height) / 2.0);

    cairo_new_sub_path(cr);
    cairo_arc(cr, x + width - r, y + r, r, -M_PI / 2.0, 0.0);
    cairo_arc(cr, x + width - r, y + height - r, r, 0.0, M_PI / 2.0);
    cairo_arc(cr, x + r, y + height - r, r, M_PI / 2.0, M_PI);
    cairo_arc(cr, x + r, y + r, r, M_PI, 3.0 * M_PI / 2.0);
    cairo_close_path(cr);
}

static gboolean
signal_bars_draw(GtkWidget *widget, cairo_t *cr)
{
    ReichwifiSignalBars *self = REICHWIFI_SIGNAL_BARS(widget);
    const double width = gtk_widget_get_allocated_width(widget);
    const double height = gtk_widget_get_allocated_height(widget);
    const double bar_width = 5.0;
    const double gap = 4.0;
    const double heights[4] = {6.0, 11.0, 16.0, 22.0};
    const double total_width = 4.0 * bar_width + 3.0 * gap;
    const double start_x = floor((width - total_width) / 2.0);
    const double bottom = height - 2.0;
    guint level = reichwifi_strength_level(self->strength);

    if (level == 0 && self->strength > 0)
        level = 1;

    for (guint i = 0; i < 4; i++) {
        const double x = start_x + (double) i * (bar_width + gap);
        const double y = bottom - heights[i];

        if (i < level)
            cairo_set_source_rgba(cr, self->color.red, self->color.green,
                                  self->color.blue, self->color.alpha);
        else
            cairo_set_source_rgb(cr, 0.13, 0.20, 0.28);
        rounded_rectangle(cr, x, y, bar_width, heights[i], 1.5);
        cairo_fill(cr);
    }
    return TRUE;
}

static void
reichwifi_signal_bars_class_init(ReichwifiSignalBarsClass *klass)
{
    GtkWidgetClass *widget_class = GTK_WIDGET_CLASS(klass);

    widget_class->draw = signal_bars_draw;
}

static void
reichwifi_signal_bars_init(ReichwifiSignalBars *self)
{
    self->strength = 0;
    self->color.red = 0.21;
    self->color.green = 0.84;
    self->color.blue = 0.96;
    self->color.alpha = 1.0;
    gtk_widget_set_size_request(GTK_WIDGET(self), 34, 26);
    gtk_widget_set_halign(GTK_WIDGET(self), GTK_ALIGN_CENTER);
    gtk_widget_set_valign(GTK_WIDGET(self), GTK_ALIGN_CENTER);
}

GtkWidget *
reichwifi_signal_bars_new(void)
{
    return g_object_new(REICHWIFI_TYPE_SIGNAL_BARS, NULL);
}

void
reichwifi_signal_bars_set_strength(ReichwifiSignalBars *self, guint8 strength)
{
    g_return_if_fail(REICHWIFI_IS_SIGNAL_BARS(self));
    self->strength = MIN(strength, (guint8) 100);
    gtk_widget_queue_draw(GTK_WIDGET(self));
}

void
reichwifi_signal_bars_set_color(ReichwifiSignalBars *self, const GdkRGBA *color)
{
    g_return_if_fail(REICHWIFI_IS_SIGNAL_BARS(self));
    g_return_if_fail(color != NULL);
    self->color = *color;
    gtk_widget_queue_draw(GTK_WIDGET(self));
}
