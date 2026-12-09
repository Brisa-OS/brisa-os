/*
 * config-wifi: configurador de Wi-Fi para touch (GTK2).
 * - Mostra estado (rede, sinal, IP); "Procurar redes" (iw scan); tocar na rede + senha -> Conectar.
 * - Conecta SÓ na rede escolhida, com TX 10 dBm e power-save off (o MT7601 em TX alto trava a placa).
 * - Salva em /tmp/wpa.conf (sessão) e, se /etc for gravável, em /etc/wpa_supplicant.conf.
 */
#include <gtk/gtk.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

static GtkWidget *estado, *lista_box, *entrada_ssid, *entrada_senha, *janela;

static char *roda(const char *cmd) {
    FILE *p = popen(cmd, "r"); if (!p) return g_strdup("");
    GString *s = g_string_new(NULL); char b[512];
    while (fgets(b, sizeof b, p)) g_string_append(s, b);
    pclose(p); return g_string_free(s, FALSE);
}
static gboolean atualiza_estado(gpointer d) {
    char *link = roda("iw dev wlan0 link 2>/dev/null | sed -n 's/^\\s*SSID: //p;s/^\\s*signal: //p' | tr '\\n' ' '");
    char *ip = roda("ip -4 addr show wlan0 2>/dev/null | sed -n 's/.*inet \\([0-9.]*\\).*/\\1/p'");
    g_strstrip(link); g_strstrip(ip);
    char *t = *link ? g_strdup_printf("Conectado: %s   IP: %s", link, *ip ? ip : "(aguardando)")
                    : g_strdup("Desconectado");
    gtk_label_set_text(GTK_LABEL(estado), t);
    g_free(t); g_free(link); g_free(ip); return TRUE;
}
static void escolhe(GtkWidget *b, gpointer ssid) {
    gtk_entry_set_text(GTK_ENTRY(entrada_ssid), (const char *)ssid);
    gtk_widget_grab_focus(entrada_senha);
}
static void procura(GtkWidget *w, gpointer d) {
    gtk_label_set_text(GTK_LABEL(estado), "Procurando redes...");
    while (gtk_events_pending()) gtk_main_iteration();
    GList *f = gtk_container_get_children(GTK_CONTAINER(lista_box));
    for (GList *i = f; i; i = i->next) gtk_widget_destroy(GTK_WIDGET(i->data));
    g_list_free(f);
    char *saida = roda("ip link set wlan0 up; iw dev wlan0 scan 2>/dev/null | awk '"
                       "/^BSS/{if(s!=\"\")print g\"\\t\"s; s=\"\"; g=\"\"} /signal:/{g=$2} /SSID:/{sub(/^[ \\t]*SSID: /,\"\"); s=$0} "
                       "END{if(s!=\"\")print g\"\\t\"s}' | sort -t'\t' -k1 -g -r | awk -F'\\t' '!v[$2]++' | head -12");
    char **l = g_strsplit(saida, "\n", -1);
    for (int i = 0; l[i]; i++) {
        char *tab = strchr(l[i], '\t'); if (!tab || !tab[1]) continue;
        *tab = 0; const char *ssid = tab + 1;
        char *rot = g_strdup_printf("%s   (%s dBm)", ssid, l[i]);
        GtkWidget *b = gtk_button_new_with_label(rot); g_free(rot);
        gtk_widget_set_size_request(b, -1, 40);
        g_signal_connect(b, "clicked", G_CALLBACK(escolhe), g_strdup(ssid));
        gtk_box_pack_start(GTK_BOX(lista_box), b, FALSE, FALSE, 2);
    }
    g_strfreev(l); g_free(saida); gtk_widget_show_all(lista_box); atualiza_estado(NULL);
}
static void conecta(GtkWidget *w, gpointer d) {
    const char *ssid = gtk_entry_get_text(GTK_ENTRY(entrada_ssid));
    const char *senha = gtk_entry_get_text(GTK_ENTRY(entrada_senha));
    if (!*ssid) { gtk_label_set_text(GTK_LABEL(estado), "Escolha uma rede"); return; }
    FILE *f = fopen("/tmp/wpa.conf", "w");
    if (!f) { gtk_label_set_text(GTK_LABEL(estado), "Erro ao gravar /tmp/wpa.conf"); return; }
    if (*senha) {   /* wpa_passphrase gera a PSK (não guarda a senha em texto) */
        char *q1 = g_shell_quote(ssid), *q2 = g_shell_quote(senha);
        char *cmd = g_strdup_printf("wpa_passphrase %s %s | grep -v '#psk='", q1, q2);
        char *c = roda(cmd); fputs(c, f); g_free(c); g_free(cmd); g_free(q1); g_free(q2);
    } else fprintf(f, "network={\n ssid=\"%s\"\n key_mgmt=NONE\n}\n", ssid);
    fclose(f); chmod("/tmp/wpa.conf", 0600);
    system("cp /tmp/wpa.conf /etc/wpa_supplicant.conf 2>/dev/null; chmod 600 /etc/wpa_supplicant.conf 2>/dev/null; mountpoint -q /mnt/sd && cp /tmp/wpa.conf /mnt/sd/wpa.conf && chmod 600 /mnt/sd/wpa.conf && sync");
    gtk_label_set_text(GTK_LABEL(estado), "Conectando...");
    while (gtk_events_pending()) gtk_main_iteration();
    system("killall wpa_supplicant udhcpc 2>/dev/null; ip link set wlan0 up; iw dev wlan0 set power_save off; "
           "iw dev wlan0 set txpower fixed 1000; wpa_supplicant -B -i wlan0 -c /tmp/wpa.conf >/dev/null 2>&1; "
           "(udhcpc -i wlan0 -b -t 10 -x hostname:ainol-novo7 >/dev/null 2>&1; iw dev wlan0 set txpower fixed 1000; hora-internet) &");
    gtk_entry_set_text(GTK_ENTRY(entrada_senha), "");
}
static void desconecta(GtkWidget *w, gpointer d) {
    system("killall wpa_supplicant udhcpc 2>/dev/null; ip addr flush dev wlan0; rm -f /tmp/wpa.conf /mnt/sd/wpa.conf; sync");
    atualiza_estado(NULL);
}
static GtkWidget *botao(const char *t, GCallback cb) {
    GtkWidget *b = gtk_button_new_with_label(t); gtk_widget_set_size_request(b, 150, 44);
    g_signal_connect(b, "clicked", cb, NULL); return b;
}
int main(int argc, char **argv) {
    gtk_init(&argc, &argv);
    janela = gtk_window_new(GTK_WINDOW_TOPLEVEL);
    gtk_window_set_title(GTK_WINDOW(janela), "Wi-Fi");
    g_signal_connect(janela, "destroy", G_CALLBACK(gtk_main_quit), NULL);
    GtkWidget *v = gtk_vbox_new(FALSE, 6); gtk_container_set_border_width(GTK_CONTAINER(v), 8);
    estado = gtk_label_new("..."); gtk_box_pack_start(GTK_BOX(v), estado, FALSE, FALSE, 4);
    GtkWidget *h = gtk_hbox_new(FALSE, 6);
    gtk_box_pack_start(GTK_BOX(h), botao("Procurar redes", G_CALLBACK(procura)), FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(h), botao("Desconectar", G_CALLBACK(desconecta)), FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(v), h, FALSE, FALSE, 0);
    GtkWidget *sc = gtk_scrolled_window_new(NULL, NULL);
    gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(sc), GTK_POLICY_NEVER, GTK_POLICY_AUTOMATIC);
    gtk_widget_set_size_request(sc, -1, 200);
    lista_box = gtk_vbox_new(FALSE, 2);
    gtk_scrolled_window_add_with_viewport(GTK_SCROLLED_WINDOW(sc), lista_box);
    gtk_box_pack_start(GTK_BOX(v), sc, TRUE, TRUE, 0);
    GtkWidget *t = gtk_table_new(2, 2, FALSE);
    gtk_table_attach_defaults(GTK_TABLE(t), gtk_label_new("Rede:"), 0, 1, 0, 1);
    entrada_ssid = gtk_entry_new(); gtk_table_attach_defaults(GTK_TABLE(t), entrada_ssid, 1, 2, 0, 1);
    gtk_table_attach_defaults(GTK_TABLE(t), gtk_label_new("Senha:"), 0, 1, 1, 2);
    entrada_senha = gtk_entry_new(); gtk_entry_set_visibility(GTK_ENTRY(entrada_senha), FALSE);
    gtk_table_attach_defaults(GTK_TABLE(t), entrada_senha, 1, 2, 1, 2);
    gtk_box_pack_start(GTK_BOX(v), t, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(v), botao("Conectar", G_CALLBACK(conecta)), FALSE, FALSE, 4);
    gtk_container_add(GTK_CONTAINER(janela), v);
    gtk_widget_show_all(janela);
    atualiza_estado(NULL); g_timeout_add_seconds(3, atualiza_estado, NULL);
    gtk_main(); return 0;
}
