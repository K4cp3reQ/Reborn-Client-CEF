// First step of the CEF port: one window showing login.html, with messages reaching C++.
#include <windows.h>
#include <filesystem>
#include <string>
#include "include/cef_app.h"
#include "include/cef_client.h"
#include "include/cef_parser.h"
#include "include/wrapper/cef_message_router.h"
#include "include/wrapper/cef_stream_resource_handler.h"

namespace {
constexpr char kOrigin[] = "http://steamui.localhost/";
std::filesystem::path g_ui;

// Serves the ui folder at the same address the WebView2 build uses.
class UiFiles : public CefSchemeHandlerFactory {
    CefRefPtr<CefResourceHandler> Create(CefRefPtr<CefBrowser>, CefRefPtr<CefFrame>,
                                         const CefString&, CefRefPtr<CefRequest> req) override {
        CefURLParts parts;
        if (!CefParseURL(req->GetURL(), parts)) return nullptr;
        const std::wstring p = CefString(&parts.path).ToWString();
        if (p.size() < 2 || p.find(L"..") != std::wstring::npos ||
            p.find_first_of(L":\\%") != std::wstring::npos) return nullptr;
        const auto file = g_ui / p.substr(1);
        auto stream = CefStreamReader::CreateForFile(file.wstring());
        if (!stream) return nullptr;
        std::string ext = file.extension().string();
        if (!ext.empty()) ext.erase(0, 1);
        return new CefStreamResourceHandler(CefGetMimeType(ext), stream);
    }
    IMPLEMENT_REFCOUNTING(UiFiles);
};

// Renderer side: adds window.ipc.postMessage, which the UI already calls.
class App : public CefApp, public CefRenderProcessHandler {
public:
    CefRefPtr<CefRenderProcessHandler> GetRenderProcessHandler() override { return this; }
    void OnWebKitInitialized() override { router_ = CefMessageRouterRendererSide::Create({}); }
    void OnContextCreated(CefRefPtr<CefBrowser> b, CefRefPtr<CefFrame> f,
                          CefRefPtr<CefV8Context> c) override {
        if (!f->IsMain() || f->GetURL().ToString().rfind(kOrigin, 0) != 0) return;
        router_->OnContextCreated(b, f, c);
        f->ExecuteJavaScript("window.ipc={postMessage:function(s){"
                             "window.cefQuery({request:s});}};", f->GetURL(), 0);
    }
    void OnContextReleased(CefRefPtr<CefBrowser> b, CefRefPtr<CefFrame> f,
                           CefRefPtr<CefV8Context> c) override {
        router_->OnContextReleased(b, f, c);
    }
    bool OnProcessMessageReceived(CefRefPtr<CefBrowser> b, CefRefPtr<CefFrame> f,
                                  CefProcessId id, CefRefPtr<CefProcessMessage> m) override {
        return router_->OnProcessMessageReceived(b, f, id, m);
    }
private:
    CefRefPtr<CefMessageRouterRendererSide> router_;
    IMPLEMENT_REFCOUNTING(App);
};

// Browser side: receives those messages.
class Client : public CefClient, public CefLifeSpanHandler, public CefRequestHandler,
               public CefMessageRouterBrowserSide::Handler {
public:
    Client() {
        router_ = CefMessageRouterBrowserSide::Create({});
        router_->AddHandler(this, false);
    }
    CefRefPtr<CefLifeSpanHandler> GetLifeSpanHandler() override { return this; }
    CefRefPtr<CefRequestHandler> GetRequestHandler() override { return this; }
    bool OnProcessMessageReceived(CefRefPtr<CefBrowser> b, CefRefPtr<CefFrame> f,
                                  CefProcessId id, CefRefPtr<CefProcessMessage> m) override {
        return router_->OnProcessMessageReceived(b, f, id, m);
    }
    bool OnQuery(CefRefPtr<CefBrowser>, CefRefPtr<CefFrame> f, int64_t, const CefString& request,
                 bool, CefRefPtr<Callback> cb) override {
        if (f->GetURL().ToString().rfind(kOrigin, 0) != 0) return false;
        // TODO: hand this to the existing handler in src/main.cpp. Not logged: may hold a password.
        MessageBoxW(nullptr, L"Message received from the UI", L"CEF prototype", MB_OK);
        cb->Success("");
        return true;
    }
    bool OnBeforeBrowse(CefRefPtr<CefBrowser> b, CefRefPtr<CefFrame> f,
                        CefRefPtr<CefRequest> req, bool, bool) override {
        if (req->GetURL().ToString().rfind(kOrigin, 0) != 0) return true;  // block other sites
        router_->OnBeforeBrowse(b, f);
        return false;
    }
    void OnRenderProcessTerminated(CefRefPtr<CefBrowser> b, TerminationStatus, int,
                                   const CefString&) override {
        router_->OnRenderProcessTerminated(b);
    }
    void OnBeforeClose(CefRefPtr<CefBrowser> b) override {
        router_->OnBeforeClose(b);
        CefQuitMessageLoop();
    }
private:
    CefRefPtr<CefMessageRouterBrowserSide> router_;
    IMPLEMENT_REFCOUNTING(Client);
};
}  // namespace

int APIENTRY wWinMain(HINSTANCE instance, HINSTANCE, LPWSTR, int) {
    CefMainArgs args(instance);
    CefRefPtr<App> app(new App);
    const int code = CefExecuteProcess(args, app, nullptr);
    if (code >= 0) return code;  // this was a CEF helper process

    wchar_t exe[MAX_PATH]{};
    GetModuleFileNameW(nullptr, exe, MAX_PATH);
    g_ui = std::filesystem::path(exe).parent_path() / L"ui";

    CefSettings settings;
    settings.no_sandbox = true;
    wchar_t local[MAX_PATH]{};
    GetEnvironmentVariableW(L"LOCALAPPDATA", local, MAX_PATH);
    CefString(&settings.root_cache_path) = std::wstring(local) + L"\\RebornCefPrototype";
    if (!CefInitialize(args, settings, app, nullptr)) return 1;
    CefRegisterSchemeHandlerFactory("http", "steamui.localhost", new UiFiles);

    CefWindowInfo window;
    window.SetAsPopup(nullptr, "Reborn login (CEF)");
    window.bounds = CefRect(200, 100, 720, 640);
    window.runtime_style = CEF_RUNTIME_STYLE_ALLOY;
    CefBrowserHost::CreateBrowser(window, new Client, std::string(kOrigin) + "login.html",
                                  CefBrowserSettings(), nullptr, nullptr);
    CefRunMessageLoop();
    CefShutdown();
    return 0;
}
