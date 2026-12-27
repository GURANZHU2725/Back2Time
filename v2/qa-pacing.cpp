// Test-only offscreen D3D11 workload. No desktop or game capture, OSD, hooks or clock changes.
// Samples the optional MSI Afterburner monitoring block read-only. No control channel.
#include <windows.h>
#include <d3d11_4.h>
#include <dxgi.h>
#include <d3dcompiler.h>
#include <wrl/client.h>
#include <cstdio>
#include <algorithm>
#include <cstdint>
using Microsoft::WRL::ComPtr;
static int64_t ticks(){LARGE_INTEGER t;QueryPerformanceCounter(&t);return t.QuadPart;}
static double localMS(){
    FILETIME utc,local;GetSystemTimePreciseAsFileTime(&utc);FileTimeToLocalFileTime(&utc,&local);
    ULARGE_INTEGER now;now.LowPart=local.dwLowDateTime;now.HighPart=local.dwHighDateTime;
    return double(now.QuadPart%864000000000ULL)/10000.;
}
struct Monitoring {
    HANDLE f=OpenFileMappingW(FILE_MAP_READ,FALSE,L"MAHMSharedMemory");
    const char *p=f?(const char*)MapViewOfFile(f,FILE_MAP_READ,0,0,0):nullptr;
    int gpu=-1;
    static DWORD word(const char *at){DWORD x;memcpy(&x,at,4);return x;}
    Monitoring(){
        if(!p)return;
        MEMORY_BASIC_INFORMATION area{};
        if(!VirtualQuery(p,&area,sizeof(area))||word(p)!=0x4d41484d||word(p+4)<0x20000||word(p+8)<32)return;
        const uint64_t n=word(p+12),stride=word(p+16),offset=word(p+8),gpus=word(p+24),gs=word(p+28);
        if(n>4096||gpus>64||stride<1324||gs<780||offset+n*stride+gpus*gs>area.RegionSize)return;
        for(unsigned i=0;i<gpus;i++){
            const char *s=p+offset+n*stride+i*gs+520;
            if(strstrSafe(s,"NVIDIA")||strstrSafe(s,"GeForce")){gpu=int(i);break;}
        }
    }
    static bool strstrSafe(const char *s,const char *name){char local[261]={};memcpy(local,s,260);return strstr(local,name)!=nullptr;}
    ~Monitoring(){if(p)UnmapViewOfFile(p);if(f)CloseHandle(f);}
    void sample(float &usage,float &video){
        usage=video=-1;
        if(gpu<0||!p||word(p)!=0x4d41484d)return;
        const auto n=word(p+12),stride=word(p+16),offset=word(p+8);
        MEMORY_BASIC_INFORMATION area{};
        if(!VirtualQuery(p,&area,sizeof(area))||n>4096||stride<1324||uint64_t(stride)*n+offset>area.RegionSize)return;
        for(DWORD i=0;i<n;i++){
            const char *entry=p+offset+size_t(i)*stride;
            if(word(entry+1316)!=DWORD(gpu))continue;
            auto key=word(entry+1320);float v=0;memcpy(&v,entry+1300,4);
            if(v>=0&&v<=100){if(key==0x30)usage=v;if(key==0x33)video=v;}
        }
    }
};
#define TRY(e) if(FAILED(e))return __LINE__
int main(){
    if(GetFileAttributesW(L"qa-portable-only")==INVALID_FILE_ATTRIBUTES)return 2;
    ComPtr<IDXGIFactory1> factory;TRY(CreateDXGIFactory1(IID_PPV_ARGS(&factory)));
    ComPtr<IDXGIAdapter1> adapter;
    for(UINT i=0;factory->EnumAdapters1(i,&adapter)==S_OK;++i){
        DXGI_ADAPTER_DESC1 desc{};adapter->GetDesc1(&desc);
        if(desc.VendorId==0x10de)break;
        adapter.Reset();
    }
    if(!adapter)return 3;
    ComPtr<ID3D11Device> device;ComPtr<ID3D11DeviceContext> ctx;
    TRY(D3D11CreateDevice(adapter.Get(),D3D_DRIVER_TYPE_UNKNOWN,nullptr,0,nullptr,0,D3D11_SDK_VERSION,&device,nullptr,&ctx));
    const char *shader=R"(
    float4 screen(uint id:SV_VertexID):SV_POSITION{return float4(id==1?3:-1,id==2?3:-1,0,1);}
    float4 shade(float4 pos:SV_POSITION):SV_TARGET{
        float2 v=pos.xy*.005;
        [loop]for(int i=0;i<28;i++)v=sin(float2(v.y,v.x)+v*.11+i*.005);
        return float4(v*.4+.5,0,1);
    })";
    ComPtr<ID3DBlob> vs,ps;TRY(D3DCompile(shader,strlen(shader),nullptr,nullptr,nullptr,"screen","vs_5_0",0,0,&vs,nullptr));
    TRY(D3DCompile(shader,strlen(shader),nullptr,nullptr,nullptr,"shade","ps_5_0",0,0,&ps,nullptr));
    ComPtr<ID3D11VertexShader> vert;ComPtr<ID3D11PixelShader> pixel;
    TRY(device->CreateVertexShader(vs->GetBufferPointer(),vs->GetBufferSize(),nullptr,&vert));
    TRY(device->CreatePixelShader(ps->GetBufferPointer(),ps->GetBufferSize(),nullptr,&pixel));
    ctx->VSSetShader(vert.Get(),nullptr,0);ctx->PSSetShader(pixel.Get(),nullptr,0);
    ctx->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
    D3D11_RASTERIZER_DESC desc{};desc.FillMode=D3D11_FILL_SOLID;desc.CullMode=D3D11_CULL_NONE;desc.DepthClipEnable=TRUE;
    ComPtr<ID3D11RasterizerState> raster;TRY(device->CreateRasterizerState(&desc,&raster));ctx->RSSetState(raster.Get());
    D3D11_QUERY_DESC numbers{D3D11_QUERY_PIPELINE_STATISTICS,0};
    ComPtr<ID3D11Query> stats;TRY(device->CreateQuery(&numbers,&stats));
    D3D11_TEXTURE2D_DESC d{2560,1440,1,1,DXGI_FORMAT_R8G8B8A8_UNORM,{1,0},D3D11_USAGE_DEFAULT,D3D11_BIND_RENDER_TARGET,0,0};
    ComPtr<ID3D11Texture2D> target;TRY(device->CreateTexture2D(&d,nullptr,&target));
    ComPtr<ID3D11RenderTargetView> view;TRY(device->CreateRenderTargetView(target.Get(),nullptr,&view));
    ctx->OMSetRenderTargets(1,view.GetAddressOf(),nullptr);
    D3D11_VIEWPORT viewport{0,0,2560,1440,0,1};ctx->RSSetViewports(1,&viewport);
    ComPtr<ID3D11Device5> dev5;ComPtr<ID3D11DeviceContext4> ctx4;
    TRY(device.As(&dev5));TRY(ctx.As(&ctx4));
    ComPtr<ID3D11Fence> fence;TRY(dev5->CreateFence(0,D3D11_FENCE_FLAG_NONE,IID_PPV_ARGS(&fence)));
    HANDLE complete=CreateEventW(nullptr,FALSE,FALSE,nullptr);if(!complete)return 9;
    HANDLE timer=CreateWaitableTimerExW(nullptr,nullptr,CREATE_WAITABLE_TIMER_HIGH_RESOLUTION,TIMER_ALL_ACCESS);
    if(!timer)return 4;
    FILE *out=nullptr;if(fopen_s(&out,"pacing.csv","w")||!out)return 5;
    setvbuf(out,nullptr,_IOFBF,128*1024);
    fprintf(out,"ms,frame_ms,draw_ms,gpu,vid\n");
    Monitoring m;float gpu=-1,vid=-1;
    LARGE_INTEGER freq;QueryPerformanceFrequency(&freq);
    const int load=GetFileAttributesW(L"pacing-extra")!=INVALID_FILE_ATTRIBUTES?36:GetFileAttributesW(L"pacing-load")!=INVALID_FILE_ATTRIBUTES?16:1;
    auto start=ticks(),prev=start,due=start;
    for(int i=0;ticks()-start<freq.QuadPart*130;++i){
        if(i%24==0){
            if(GetFileAttributesW(L"pacing-quit")!=INVALID_FILE_ATTRIBUTES)break;
            m.sample(gpu,vid);
        }
        auto t=ticks();
        if(i==10)ctx->Begin(stats.Get());
        for(int repeat=0;repeat<load;++repeat)ctx->Draw(3,0);
        if(i==10)ctx->End(stats.Get());
        TRY(ctx4->Signal(fence.Get(),i+1));ctx->Flush();
        TRY(fence->SetEventOnCompletion(i+1,complete));
        if(WaitForSingleObject(complete,3000)!=WAIT_OBJECT_0)return 6;
        if(i==10){
            D3D11_QUERY_DATA_PIPELINE_STATISTICS counts{};
            TRY(ctx->GetData(stats.Get(),&counts,sizeof(counts),0));
            if(counts.PSInvocations<UINT64(2560)*1440*load)return 7;
            FILE *check=nullptr;
            if(fopen_s(&check,"pacing-pixels.txt","w")||!check)return 8;
            fprintf(check,"%llu",counts.PSInvocations);fclose(check);
        }
        auto stop=ticks();
        fprintf(out,"%.3f,%.3f,%.3f,%.1f,%.1f\n",localMS(),1000.*(stop-prev)/freq.QuadPart,1000.*(stop-t)/freq.QuadPart,gpu,vid);
        prev=stop;
        due+=freq.QuadPart/144;
        auto left=due-ticks();
        if(left>0){
            LARGE_INTEGER wait;wait.QuadPart=-std::max<int64_t>(1,left*10000000/freq.QuadPart);
            SetWaitableTimer(timer,&wait,0,nullptr,nullptr,FALSE);WaitForSingleObject(timer,30);
        }else due=stop;
    }
    fclose(out);CloseHandle(complete);CloseHandle(timer);return 0;
}
