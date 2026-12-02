// Adaptacao 5: audio + video na MESMA pipeline, em duas portas RTP (5000 audio, 5004 video)
#include <gst/gst.h>
#include <cstdio>
#define MK(var, fab) GstElement *var = gst_element_factory_make(fab, #var)
int main(int argc, char *argv[]) {
    gst_init(&argc, &argv);
    const char *host = argc > 1 ? argv[1] : "127.0.0.1";
    GstElement *pipeline = gst_pipeline_new("tx-av");
    // ramo de audio
    MK(asrc, "audiotestsrc"); MK(aconv, "audioconvert"); MK(ares, "audioresample");
    MK(aenc, "opusenc"); MK(apay, "rtpopuspay"); MK(asink, "udpsink");
    // ramo de video
    MK(vsrc, "videotestsrc"); MK(vconv, "videoconvert"); MK(venc, "x264enc");
    MK(vpay, "rtph264pay"); MK(vsink, "udpsink");
    g_object_set(asrc, "is-live", TRUE, nullptr);
    g_object_set(vsrc, "is-live", TRUE, nullptr);
    gst_util_set_object_arg(G_OBJECT(venc), "tune", "zerolatency");
    g_object_set(apay, "pt", 96, nullptr);
    g_object_set(vpay, "pt", 96, "config-interval", 1, nullptr);
    g_object_set(asink, "host", host, "port", 5000, nullptr);
    g_object_set(vsink, "host", host, "port", 5004, "sync", FALSE, nullptr);
    gst_bin_add_many(GST_BIN(pipeline), asrc, aconv, ares, aenc, apay, asink,
                     vsrc, vconv, venc, vpay, vsink, nullptr);
    if (!gst_element_link_many(asrc, aconv, ares, aenc, apay, asink, nullptr) ||
        !gst_element_link_many(vsrc, vconv, venc, vpay, vsink, nullptr)) return 1;
    GMainLoop *loop = g_main_loop_new(nullptr, FALSE);
    gst_element_set_state(pipeline, GST_STATE_PLAYING);
    g_main_loop_run(loop);
    return 0;
}
