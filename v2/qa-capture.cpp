// Self-only Windows Graphics Capture check. No desktop access or images on disk.
// First capture an unprotected synthetic BK2T card, then repeat with the same
// exclusion function used by the live start/save overlays and count pixels.
#include <windows.h>
#include <d3d11.h>
#include <wrl.h>
#include <wrl/wrappers/corewrappers.h>
#include <windows.graphics.capture.h>
#include <windows.graphics.capture.interop.h>
#include <windows.graphics.directx.direct3d11.interop.h>
#include "game-badge.hpp"
using Microsoft::WRL::ComPtr;
using Microsoft::WRL::Wrappers::HStringReference;
namespace cap=ABI::Windows::Graphics::Capture;
namespace gfx=ABI::Windows::Graphics;
namespace dx=gfx::DirectX;
struct Result {HRESULT hr=S_OK;int frames=0,lit=0;};
#define REQUIRE(x) do{HRESULT h=(x);if(FAILED(h)){result.hr=h;printf("stage %d result 0x%lx\n",__LINE__,h);return result;}}while(0)
static Result inspect(HWND target){
    DWORD owner=0;
    if(!GetWindowThreadProcessId(target,&owner)||owner!=GetCurrentProcessId())return {E_INVALIDARG};
    Result result;
    Microsoft::WRL::Wrappers::RoInitializeWrapper runtime(RO_INIT_MULTITHREADED);
    REQUIRE(runtime);
    ComPtr<IGraphicsCaptureItemInterop> interop;
    REQUIRE(RoGetActivationFactory(HStringReference(RuntimeClass_Windows_Graphics_Capture_GraphicsCaptureItem).Get(),IID_PPV_ARGS(&interop)));
    ComPtr<cap::IGraphicsCaptureItem> item;
    REQUIRE(interop->CreateForWindow(target,IID_PPV_ARGS(&item)));
    gfx::SizeInt32 size{};REQUIRE(item->get_Size(&size));
    if(size.Width<1||size.Height<1||size.Width>1600||size.Height>800)return {E_INVALIDARG};
    ComPtr<ID3D11Device> dev;ComPtr<ID3D11DeviceContext> ctx;
    REQUIRE(D3D11CreateDevice(nullptr,D3D_DRIVER_TYPE_HARDWARE,nullptr,D3D11_CREATE_DEVICE_BGRA_SUPPORT,
                               nullptr,0,D3D11_SDK_VERSION,&dev,nullptr,&ctx));
    ComPtr<IDXGIDevice> gpu;ComPtr<IInspectable> raw;
    REQUIRE(dev.As(&gpu));REQUIRE(CreateDirect3D11DeviceFromDXGIDevice(gpu.Get(),&raw));
    ComPtr<dx::Direct3D11::IDirect3DDevice> dd;REQUIRE(raw.As(&dd));
    ComPtr<cap::IDirect3D11CaptureFramePoolStatics2> fp;
    REQUIRE(RoGetActivationFactory(HStringReference(RuntimeClass_Windows_Graphics_Capture_Direct3D11CaptureFramePool).Get(),IID_PPV_ARGS(&fp)));
    ComPtr<cap::IDirect3D11CaptureFramePool> pool;
    REQUIRE(fp->CreateFreeThreaded(dd.Get(),dx::DirectXPixelFormat_B8G8R8A8UIntNormalized,2,size,&pool));
    ComPtr<cap::IGraphicsCaptureSession> session;
    REQUIRE(pool->CreateCaptureSession(item.Get(),&session));
    REQUIRE(session->StartCapture());
    auto start=GetTickCount64();
    while(GetTickCount64()-start<1300&&result.frames<5){
        ComPtr<cap::IDirect3D11CaptureFrame> frame;
        REQUIRE(pool->TryGetNextFrame(&frame));
        if(!frame){Sleep(10);continue;}
        ComPtr<dx::Direct3D11::IDirect3DSurface> surface;
        ComPtr<Windows::Graphics::DirectX::Direct3D11::IDirect3DDxgiInterfaceAccess> bridge;
        REQUIRE(frame->get_Surface(&surface));REQUIRE(surface.As(&bridge));
        ComPtr<ID3D11Texture2D> input,staging;REQUIRE(bridge->GetInterface(IID_PPV_ARGS(&input)));
        D3D11_TEXTURE2D_DESC tex;input->GetDesc(&tex);
        tex.BindFlags=0;tex.Usage=D3D11_USAGE_STAGING;tex.MiscFlags=0;tex.CPUAccessFlags=D3D11_CPU_ACCESS_READ;
        REQUIRE(dev->CreateTexture2D(&tex,nullptr,&staging));
        ctx->CopyResource(staging.Get(),input.Get());
        D3D11_MAPPED_SUBRESOURCE data{};
        REQUIRE(ctx->Map(staging.Get(),0,D3D11_MAP_READ,0,&data));
        int count=0;
        for(int y=0;y<size.Height;y++){
            auto line=static_cast<BYTE*>(data.pData)+y*data.RowPitch;
            for(int x=0;x<size.Width;x++)if(line[4*x+1]>48)++count;
        }
        ctx->Unmap(staging.Get(),0);
        result.lit=qMax(count,result.lit);++result.frames;
    }
    ComPtr<ABI::Windows::Foundation::IClosable> close;
    if(SUCCEEDED(session.As(&close)))close->Close();
    if(SUCCEEDED(pool.As(&close)))close->Close();
    return result;
}
int main(int argc,char **argv){
    QApplication app(argc,argv);
    app.setQuitOnLastWindowClosed(false);
    bt::light=true;
    auto measure=[&](bool protect,bool saved){
        bt::BadgePreview panel;
        panel.setWindowFlags(Qt::Tool|Qt::FramelessWindowHint|Qt::WindowDoesNotAcceptFocus|Qt::WindowTransparentForInput);
        panel.saved=saved;
        panel.setAttribute(Qt::WA_TranslucentBackground);
        panel.setAttribute(Qt::WA_ShowWithoutActivating);
        panel.move(-20000,-20000);
        HWND win=(HWND)panel.winId();
        auto style=GetWindowLongPtrW(win,GWL_EXSTYLE);
        SetWindowLongPtrW(win,GWL_EXSTYLE,style|WS_EX_LAYERED|WS_EX_NOACTIVATE|WS_EX_TRANSPARENT|WS_EX_TOOLWINDOW);
        if(protect&&!bt::badge::excludeWindow(win))return Result{E_UNEXPECTED};
        panel.show();panel.repaint();
        auto future=std::async(std::launch::async,inspect,win);
        while(future.wait_for(std::chrono::milliseconds(4))!=std::future_status::ready){
            QCoreApplication::processEvents();panel.update();
        }
        Result r=future.get();
        printf("WGC save=%d flag=%d f=%d lit=%d hr=0x%lx\n",saved,protect,r.frames,r.lit,r.hr);
        panel.hide();return r;
    };
    for(bool saved:{false,true}){
        auto ref=measure(false,saved);
        if(FAILED(ref.hr)||!ref.frames||ref.lit<3000)return 2;
        auto test=measure(true,saved);
        if((FAILED(test.hr)&&test.hr!=E_ACCESSDENIED)||test.lit>0)return 3;
    }
    puts("PASS WGC saw the two test cards only with exclusion off");
    return 0;
}
