// Adaptacao 2: transmitir um ARQUIVO de audio (WAV, MP3, OGG...) por Opus/RTP
// filesrc -> decodebin ~(pad-added)~> audioconvert -> audioresample -> opusenc -> rtpopuspay -> udpsink
// Uso: ./tx_arquivo <arquivo> <host> <porta>
#include <gst/gst.h>
#include <cstdio>
#include <cstdlib>

// decodebin so cria o pad de saida quando descobre o formato: liga aqui
static void ao_pad_novo(GstElement *, GstPad *novo, gpointer dados) {
    GstElement *conv = (GstElement *)dados;
    GstPad *entrada = gst_element_get_static_pad(conv, "sink");
    GstCaps *caps = gst_pad_get_current_caps(novo);
    const gchar *tipo = gst_structure_get_name(gst_caps_get_structure(caps, 0));
    if (g_str_has_prefix(tipo, "audio/") && !gst_pad_is_linked(entrada))
        gst_pad_link(novo, entrada);
    gst_caps_unref(caps);
    gst_object_unref(entrada);
}

static gboolean ao_mensagem(GstBus *, GstMessage *msg, gpointer loop) {
    if (GST_MESSAGE_TYPE(msg) == GST_MESSAGE_ERROR) {
        GError *err; gst_message_parse_error(msg, &err, nullptr);
        g_printerr("Erro em %s: %s\n", GST_OBJECT_NAME(msg->src), err->message);
        g_error_free(err); g_main_loop_quit((GMainLoop *)loop);
    } else if (GST_MESSAGE_TYPE(msg) == GST_MESSAGE_EOS) {
        printf("Fim do arquivo\n");
        g_main_loop_quit((GMainLoop *)loop);
    }
    return TRUE;
}

int main(int argc, char *argv[]) {
    gst_init(&argc, &argv);
    if (argc < 4) { g_printerr("Uso: %s <arquivo> <host> <porta>\n", argv[0]); return 1; }

    GstElement *pipeline = gst_pipeline_new("transmissor");
    GstElement *src    = gst_element_factory_make("filesrc", "src");
    GstElement *decbin = gst_element_factory_make("decodebin", "decbin");
    GstElement *conv   = gst_element_factory_make("audioconvert", "conv");
    GstElement *resamp = gst_element_factory_make("audioresample", "resamp");
    GstElement *enc    = gst_element_factory_make("opusenc", "enc");
    GstElement *pay    = gst_element_factory_make("rtpopuspay", "pay");
    GstElement *sink   = gst_element_factory_make("udpsink", "sink");
    if (!pipeline || !src || !decbin || !conv || !resamp || !enc || !pay || !sink) return 1;

    g_object_set(src, "location", argv[1], nullptr);
    g_object_set(enc, "bitrate", 64000, nullptr);
    g_object_set(pay, "pt", 96, nullptr);
    g_object_set(sink, "host", argv[2], "port", atoi(argv[3]), "sync", TRUE, nullptr); // sync=TRUE: envia em tempo real

    gst_bin_add_many(GST_BIN(pipeline), src, decbin, conv, resamp, enc, pay, sink, nullptr);
    if (!gst_element_link(src, decbin) ||                                   // parte fixa 1
        !gst_element_link_many(conv, resamp, enc, pay, sink, nullptr)) {    // parte fixa 2
        g_printerr("Falha ao ligar\n"); return 1;
    }
    g_signal_connect(decbin, "pad-added", G_CALLBACK(ao_pad_novo), conv);   // ponte dinamica

    GMainLoop *loop = g_main_loop_new(nullptr, FALSE);
    GstBus *bus = gst_element_get_bus(pipeline);
    gst_bus_add_watch(bus, ao_mensagem, loop);
    gst_object_unref(bus);
    gst_element_set_state(pipeline, GST_STATE_PLAYING);
    printf("Transmitindo %s para %s:%s\n", argv[1], argv[2], argv[3]);
    g_main_loop_run(loop);
    gst_element_set_state(pipeline, GST_STATE_NULL);
    gst_object_unref(pipeline);
    g_main_loop_unref(loop);
    return 0;
}
