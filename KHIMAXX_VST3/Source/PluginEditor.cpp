#include "PluginEditor.h"
#include <BinaryData.h>
#include <optional>

static std::optional<juce::WebBrowserComponent::Resource> provide(KhxProcessor& p, const juce::String& url) {
    if (url != "/" && url != "/index.html") return std::nullopt;
    auto html = juce::String::fromUTF8(BinaryData::index_html, BinaryData::index_htmlSize);
    const auto st = p.getUiState();
    const auto inject = "window.KHX_INIT={s:" + (st.isEmpty() ? juce::String("null") : st) + "};";
    const int i = html.indexOf("<script>");
    if (i >= 0) html = html.substring(0, i + 8) + inject + html.substring(i + 8);
    const auto* d = reinterpret_cast<const std::byte*>(html.toRawUTF8());
    return juce::WebBrowserComponent::Resource{ std::vector<std::byte>(d, d + html.getNumBytesAsUTF8()), juce::String("text/html") };
}

static juce::WebBrowserComponent::Options makeOptions(KhxProcessor& p) {
    using O = juce::WebBrowserComponent::Options;
    return O{}
        .withBackend(O::Backend::webview2)
        .withWinWebView2Options(O::WinWebView2{}.withUserDataFolder(
            juce::File::getSpecialLocation(juce::File::tempDirectory).getChildFile("KHIMAXX_webview")))
        .withNativeIntegrationEnabled()
        .withResourceProvider([&p](const juce::String& url) { return provide(p, url); })
        .withEventListener("khx_state", [&p](juce::var v) { p.setUiState(v.getProperty("json", {}).toString()); })
        .withEventListener("khx_note", [&p](juce::var v) {
            p.uiNote((int)v.getProperty("m", 60), (float)(double)v.getProperty("v", .8), (bool)v.getProperty("on", false));
        });
}

KhxEditor::KhxEditor(KhxProcessor& p) : AudioProcessorEditor(&p), proc(p), web(makeOptions(p)) {
    addAndMakeVisible(web);
    web.goToURL(juce::WebBrowserComponent::getResourceProviderRoot());
    setResizable(true, true);
    setResizeLimits(620, 425, 2000, 1370);
    getConstrainer()->setFixedAspectRatio(1240.0 / 850.0);
    setSize(1000, 685);
}
