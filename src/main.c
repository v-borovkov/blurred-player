#include "player.h"

static void on_open_files(GApplication *app, GFile **files, int n_files, const char *hint, gpointer user_data)
{
    (void)hint;
    (void)user_data;
    if (n_files > 0 && G_IS_FILE(files[0]))
    {
        char *path = g_file_get_path(files[0]);
        activate_player_with_path(GTK_APPLICATION(app), path);
        g_free(path);
    }
    else
    {
        activate_player(GTK_APPLICATION(app), NULL);
    }
}

int main(int argc, char **argv)
{
    g_setenv("GSK_RENDERER", "gl", FALSE);
    g_setenv("GTK_A11Y", "none", FALSE);

    GtkApplication *app = gtk_application_new("com.github.blurredplayer",
                                              G_APPLICATION_HANDLES_OPEN | G_APPLICATION_NON_UNIQUE);
    g_signal_connect(app, "activate", G_CALLBACK(activate_player), NULL);
    g_signal_connect(app, "open", G_CALLBACK(on_open_files), NULL);

    int status = g_application_run(G_APPLICATION(app), argc, argv);
    g_object_unref(app);
    return status;
}
