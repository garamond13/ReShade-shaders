#define DEV 0
#define OUTPUT_ASSEMBLY 0
#define SHOW_AO 0
#include "Include/GraphicalUpgrade.h"
#include "Include/GraphicalUpgradeCB.hlsli.h"
#include "SMAA/SMAA.h"

extern "C" __declspec(dllexport) const char* NAME = "BioShockInfiniteGraphicalUpgrade";
extern "C" __declspec(dllexport) const char* DESCRIPTION = "v3.0.0";
extern "C" __declspec(dllexport) const char* WEBSITE = "https://github.com/garamond13/ReShade-shaders/tree/main/Addons/BioShockInfiniteGraphicalUpgrade";

// Shader hooks.
//

constexpr Shader_hash g_cs_ao_main_high_0x1E7B9941 = 0x1E7B9941;
constexpr Shader_hash g_cs_ao_main_ultra_0x348372D0 = 0x348372D0;
constexpr Shader_hash g_cs_ao_denoise1_0xF6ED18D8 = 0xF6ED18D8;
constexpr Shader_hash g_cs_ao_denoise2_0xBA9A4DB1 = 0xBA9A4DB1;

constexpr Shader_hash g_ps_depth_copy_0x496E549B = 0x496E549B;
constexpr Shader_hash g_ps_lens_flare_0xE5427265 = 0xE5427265;
constexpr Shader_hash g_ps_downsample_0xD0DC2E58 = 0xD0DC2E58;

constexpr Shader_hash g_ps_fake_bloom_0x5E0A44B4 = 0x5E0A44B4;
constexpr Shader_hash g_ps_fake_bloom_0xFB0EE802 = 0xFB0EE802;

constexpr Shader_hash g_ps_bloom_prefilter_dof_0xC39285AF = 0xC39285AF;
constexpr Shader_hash g_ps_bloom_prefilter_dof_0x6F4F1E8F = 0x6F4F1E8F;
constexpr Shader_hash g_ps_bloom_prefilter_dof_0x9113DE68 = 0x9113DE68;
constexpr Shader_hash g_ps_bloom_prefilter_dof_0xAD03A911 = 0xAD03A911;

constexpr Shader_hash g_ps_starburst_and_lens_dirt_0x2AD953ED = 0x2AD953ED;
constexpr Shader_hash g_ps_starburst_0xB406D607 = 0xB406D607;

constexpr Shader_hash g_ps_tonemap_0x29D570D8 = 0x29D570D8;
constexpr Shader_hash g_ps_fxaa_0x27BD2A2E = 0x27BD2A2E;

//

static ID3D11Device* g_device;
static Managed_resources g_managed_resources;
static Graphical_upgrade_cb_data g_cb_data;
static Com_ptr<ID3D11Buffer> g_cb;
static int g_swapchain_width;
static int g_swapchain_height;
static bool g_force_vsync_off = true;
static bool g_force_modern_windowed = true;
static bool g_disable_lens_flare;
static bool g_disable_lens_dirt;
static float g_amd_ffx_cas_sharpness;
static float g_amd_ffx_lfga_amount;
static bool g_disable_fake_bloom;
static bool g_disable_starburst;

// XeGTAO
constexpr size_t XE_GTAO_DEPTH_MIP_LEVELS = 5;
static int g_xe_gtao_quality = 2; // 0 - Low, 1 - Medium, 2 - High, 3 - Very High, 4 - Ultra

// SMAA
static SMAA_rt_metrics g_smaa_rt_metrics;

// Bloom
static uint32_t g_bloom_nmips;
static std::vector<float> g_bloom_sigmas;
static float g_bloom_intensity = 1.0f;

// FPS limiter.
//

// Exposed to user.
static float g_user_set_fps_limit = 240.0f; // in FPS
static int g_user_set_accounted_error = 2; // in ms

static std::chrono::duration<double> g_frame_interval; // in seconds
static std::chrono::duration<double> g_accounted_error; // in seconds

//

#if DEV
static bool g_original_tonemap = true;
#endif

// Device resources.
static std::array<ID3D11UnorderedAccessView*, XE_GTAO_DEPTH_MIP_LEVELS> g_uav_xe_gtao_prefilter_depths;
static std::vector<ID3D11RenderTargetView*> g_rtv_bloom_mips_y;
static std::vector<ID3D11ShaderResourceView*> g_srv_bloom_mips_y;
static std::vector<ID3D11RenderTargetView*> g_rtv_bloom_mips_x;
static std::vector<ID3D11ShaderResourceView*> g_srv_bloom_mips_x;


// We use optimized form of the standard Gaussian function, so we need to convert the standard sigma.
static float from_standard_sigma(float sigma)
{
    return 1.0f / std::log(4.0f) / (sigma * sigma);
}

static void draw_xe_gtao(ID3D11DeviceContext* ctx)
{
    Com_ptr<ID3D11UnorderedAccessView> uav_original;
    ctx->CSGetUnorderedAccessViews(0, 1, uav_original.put());
    Com_ptr<ID3D11ShaderResourceView> srv_normal;
    ctx->CSGetShaderResources(1, 1, srv_normal.put());

    // XeGTAOPrefilterDepths16x16 pass
    //

    // Create sampler.
    [[unlikely]] if (!g_managed_resources.samplers["point_clamp"_h]) {
        create_sampler_point_clamp(g_device, g_managed_resources.samplers["point_clamp"_h].put());
    }

    // Create CS.
    [[unlikely]] if (!g_managed_resources.compute_shaders["xe_gtao_prefilter_depths16x16"_h]) {
        create_compute_shader(g_device, g_managed_resources.compute_shaders["xe_gtao_prefilter_depths16x16"_h].put(), L"XeGTAO_impl.hlsl", "prefilter_depths16x16_cs");
    }

    // Create prefilter depths views.
    [[unlikely]] if (!g_uav_xe_gtao_prefilter_depths[0]) {
        D3D11_TEXTURE2D_DESC tex_desc = {};
        tex_desc.Width = g_swapchain_width;
        tex_desc.Height = g_swapchain_height;
        tex_desc.MipLevels = XE_GTAO_DEPTH_MIP_LEVELS;
        tex_desc.ArraySize = 1;
        tex_desc.Format = DXGI_FORMAT_R32_FLOAT;
        tex_desc.SampleDesc.Count = 1;
        tex_desc.BindFlags = D3D11_BIND_SHADER_RESOURCE | D3D11_BIND_UNORDERED_ACCESS;
        Com_ptr<ID3D11Texture2D> tex;
        ensure(g_device->CreateTexture2D(&tex_desc, nullptr, tex.put()), >= 0);
        D3D11_UNORDERED_ACCESS_VIEW_DESC uav_desc = {};
        uav_desc.Format = tex_desc.Format;
        uav_desc.ViewDimension = D3D11_UAV_DIMENSION_TEXTURE2D;
        for (UINT i = 0u; i < g_uav_xe_gtao_prefilter_depths.size(); ++i) {
           uav_desc.Texture2D.MipSlice = i;
           ensure(g_device->CreateUnorderedAccessView(tex.get(), &uav_desc, &g_uav_xe_gtao_prefilter_depths[i]), >= 0);
        }
        ensure(g_device->CreateShaderResourceView(tex.get(), nullptr, g_managed_resources.shader_resource_views["xe_gtao_prefilter_depths"_h].put()), >= 0);
    }

    // Bindings.
    ctx->CSSetUnorderedAccessViews(0, g_uav_xe_gtao_prefilter_depths.size(), g_uav_xe_gtao_prefilter_depths.data(), nullptr);
    ctx->CSSetShader(g_managed_resources.compute_shaders["xe_gtao_prefilter_depths16x16"_h].get(), nullptr, 0);
    ctx->CSSetSamplers(0, 1, &g_managed_resources.samplers["point_clamp"_h]);

    ctx->Dispatch((g_swapchain_width + 16 - 1) / 16, (g_swapchain_height + 16 - 1) / 16, 1);

    // Unbind UAVs and release uav_prefilter_depths.
    static constexpr std::array<ID3D11UnorderedAccessView*, g_uav_xe_gtao_prefilter_depths.size()> uav_nulls_prefilter_depths_pass = {};
    ctx->CSSetUnorderedAccessViews(0, uav_nulls_prefilter_depths_pass.size(), uav_nulls_prefilter_depths_pass.data(), nullptr);

    //

    // XeGTAOMainPass pass
    //

    // Create CS.
    [[unlikely]] if (!g_managed_resources.compute_shaders["xe_gtao_main_pass"_h]) {
        const std::string xe_gtao_quality_val = std::to_string(g_xe_gtao_quality);
        const std::array defines = {
            D3D_SHADER_MACRO{ "XE_GTAO_QUALITY", xe_gtao_quality_val.c_str() },
            D3D_SHADER_MACRO{ nullptr, nullptr }
        };
        create_compute_shader(g_device, g_managed_resources.compute_shaders["xe_gtao_main_pass"_h].put(), L"XeGTAO_impl.hlsl", "main_pass_cs", defines.data());
    }

    // Create AO term and Edges views.
    [[unlikely]] if (!g_managed_resources.unordered_access_views["xe_gtao_main_pass"_h]) {
        D3D11_TEXTURE2D_DESC tex_desc = {};
        tex_desc.Width = g_swapchain_width;
        tex_desc.Height = g_swapchain_height;
        tex_desc.MipLevels = 1;
        tex_desc.ArraySize = 1;
        tex_desc.Format = DXGI_FORMAT_R8G8_UNORM;
        tex_desc.SampleDesc.Count = 1;
        tex_desc.BindFlags = D3D11_BIND_SHADER_RESOURCE | D3D11_BIND_UNORDERED_ACCESS;
        Com_ptr<ID3D11Texture2D> tex;
        ensure(g_device->CreateTexture2D(&tex_desc, nullptr, tex.put()), >= 0);
        ensure(g_device->CreateUnorderedAccessView(tex.get(), nullptr, g_managed_resources.unordered_access_views["xe_gtao_main_pass"_h].put()), >= 0);
        ensure(g_device->CreateShaderResourceView(tex.get(), nullptr, g_managed_resources.shader_resource_views["xe_gtao_main_pass"_h].put()), >= 0);
    }

    // Bindings.
    ctx->CSSetUnorderedAccessViews(0, 1, &g_managed_resources.unordered_access_views["xe_gtao_main_pass"_h], nullptr);
    ctx->CSSetShader(g_managed_resources.compute_shaders["xe_gtao_main_pass"_h].get(), nullptr, 0);
    const std::array srvs_main_pass = { g_managed_resources.shader_resource_views["xe_gtao_prefilter_depths"_h].get(), srv_normal.get() };
    ctx->CSSetShaderResources(0, srvs_main_pass.size(), srvs_main_pass.data());

    ctx->Dispatch((g_swapchain_width + 8 - 1) / 8, (g_swapchain_height + 8 - 1) / 8, 1);

    //

    // Doing 2 XeGTAODenoisePass passes correspond to "Denoising level: Medium" from the XeGTAO demo.

    // XeGTAODenoisePass1 pass
    //

    // Create CS.
    [[unlikely]] if (!g_managed_resources.compute_shaders["xe_gtao_denoise_pass1"_h]) {
        static constexpr std::array defines = {
            D3D_SHADER_MACRO{ "XE_GTAO_FINAL_APPLY", "0" },
            D3D_SHADER_MACRO{ nullptr, nullptr }
        };
        create_compute_shader(g_device, g_managed_resources.compute_shaders["xe_gtao_denoise_pass1"_h].put(), L"XeGTAO_impl.hlsl", "denoise_pass_cs", defines.data());
    }

    // Create AO term and Edges views.
    [[unlikely]] if (!g_managed_resources.unordered_access_views["xe_gtao_denoise_pass1"_h]) {
        D3D11_TEXTURE2D_DESC tex_desc = {};
        tex_desc.Width = g_swapchain_width;
        tex_desc.Height = g_swapchain_height;
        tex_desc.MipLevels = 1;
        tex_desc.ArraySize = 1;
        tex_desc.Format = DXGI_FORMAT_R8G8_UNORM;
        tex_desc.SampleDesc.Count = 1;
        tex_desc.BindFlags = D3D11_BIND_SHADER_RESOURCE | D3D11_BIND_UNORDERED_ACCESS;
        Com_ptr<ID3D11Texture2D> tex;
        ensure(g_device->CreateTexture2D(&tex_desc, nullptr, tex.put()), >= 0);
        ensure(g_device->CreateUnorderedAccessView(tex.get(), nullptr, g_managed_resources.unordered_access_views["xe_gtao_denoise_pass1"_h].put()), >= 0);
        ensure(g_device->CreateShaderResourceView(tex.get(), nullptr, g_managed_resources.shader_resource_views["xe_gtao_denoise_pass1"_h].put()), >= 0);
    }

    // Bindings.
    ctx->CSSetUnorderedAccessViews(0, 1, &g_managed_resources.unordered_access_views["xe_gtao_denoise_pass1"_h], nullptr);
    ctx->CSSetShader(g_managed_resources.compute_shaders["xe_gtao_denoise_pass1"_h].get(), nullptr, 0);
    ctx->CSSetShaderResources(0, 1, &g_managed_resources.shader_resource_views["xe_gtao_main_pass"_h]);

    ctx->Dispatch((g_swapchain_width + (8 * 2) - 1) / (8 * 2), (g_swapchain_height + 8 - 1) / 8,1);

    //

    // XeGTAODenoisePass2 pass
    //

    // Create CS.
    [[unlikely]] if (!g_managed_resources.compute_shaders["xe_gtao_denoise_pass2"_h]) {
        static constexpr std::array defines = {
            D3D_SHADER_MACRO{ "XE_GTAO_FINAL_APPLY", "1" },
            D3D_SHADER_MACRO{ nullptr, nullptr }
        };
        create_compute_shader(g_device, g_managed_resources.compute_shaders["xe_gtao_denoise_pass2"_h].put(), L"XeGTAO_impl.hlsl", "denoise_pass_cs", defines.data());
    }

    // Bindings.
    ctx->CSSetUnorderedAccessViews(0, 1, &uav_original, nullptr);
    ctx->CSSetShader(g_managed_resources.compute_shaders["xe_gtao_denoise_pass2"_h].get(), nullptr, 0);
    ctx->CSSetShaderResources(0, 1, &g_managed_resources.shader_resource_views["xe_gtao_denoise_pass1"_h]);

    ctx->Dispatch((g_swapchain_width + (8 * 2) - 1) / (8 * 2), (g_swapchain_height + 8 - 1) / 8, 1);

    //

    #if DEV && SHOW_AO
    Com_ptr<ID3D11Resource> resource;
    uav_original->GetResource(resource.put());
    ensure(g_device->CreateShaderResourceView(resource.get(), nullptr, g_managed_resources.shader_resource_views["ao"_h].put()), >= 0);
    #endif
}

static bool on_ps_bloom_prefilter_dof(ID3D11DeviceContext* ctx, reshade::api::command_list* cmd_list, uint32_t index_count, uint32_t instance_count, uint32_t first_index, int32_t vertex_offset, uint32_t first_instance)
{
    Com_ptr<ID3D11Buffer> cb;
    ctx->PSGetConstantBuffers(0, 1, cb.put());

    // Should be point.
    // Shader expects linear!
    Com_ptr<ID3D11SamplerState> smp_original;
    ctx->PSGetSamplers(0, 1, smp_original.put());

    // Create CB.
    [[unlikely]] if (!g_managed_resources.buffers["cb_bloom"_h]) {
        D3D11_BUFFER_DESC desc;
        cb->GetDesc(&desc);
        ensure(g_device->CreateBuffer(&desc, nullptr, g_managed_resources.buffers["cb_bloom"_h].put()), >= 0);
    }

    // Create linear sampler.
    [[unlikely]] if (!g_managed_resources.samplers["linear_clamp"_h]) {
        create_sampler_linear_clamp(g_device, g_managed_resources.samplers["linear_clamp"_h].put());
    }

    // Bindings.
    ctx->PSSetSamplers(0, 1, &g_managed_resources.samplers["linear_clamp"_h]);

    ctx->CopyResource(g_managed_resources.buffers["cb_bloom"_h].get(), cb.get());
    cmd_list->draw_indexed(index_count, instance_count, first_index, vertex_offset, first_instance);

    // Restore.
    ctx->PSSetSamplers(0, 1, &smp_original);

    return true;
}

static void on_finish_present(reshade::api::command_queue* queue, reshade::api::swapchain* swapchain)
{
    static std::chrono::high_resolution_clock::time_point start;

    // We need to account for the acctual frame time.
    const auto sleep_time = g_frame_interval - std::chrono::duration<double>(std::chrono::high_resolution_clock::now() - start);

    // Precise sleep.
    const auto sleep_start = std::chrono::high_resolution_clock::now();
    std::this_thread::sleep_for(sleep_time - g_accounted_error);
    while (std::chrono::duration<double>(std::chrono::high_resolution_clock::now() - sleep_start) < sleep_time) {
        continue;
    }

    start = std::chrono::high_resolution_clock::now();
}

static bool on_draw(reshade::api::command_list* cmd_list, uint32_t vertex_count, uint32_t instance_count, uint32_t first_vertex, uint32_t first_instance)
{
    #if 0
    return false;
    #endif

    auto ctx = (ID3D11DeviceContext*)cmd_list->get_native();
    Com_ptr<ID3D11PixelShader> ps;
    ctx->PSGetShader(ps.put(), nullptr, nullptr);
    if (!ps) {
        return false;
    }

    #if DEV
    Com_ptr<ID3D11Device> device;
    ctx->GetDevice(device.put());
    assert(device == g_device);
    #endif

    uint32_t hash;
    UINT size;
    HRESULT hr;

    size = sizeof(hash);
    hr = ps->GetPrivateData(g_ps_depth_copy_0x496E549B.get_guid(), &size, &hash);
    if (SUCCEEDED(hr) && hash == g_ps_depth_copy_0x496E549B.get_hash()) {
        // Get depth.
        Com_ptr<ID3D11RenderTargetView> rtv;
        ctx->OMGetRenderTargets(1, rtv.put(), nullptr);
        Com_ptr<ID3D11Resource> resource;
        rtv->GetResource(resource.put());
        ensure(g_device->CreateShaderResourceView(resource.get(), nullptr, g_managed_resources.shader_resource_views["depth"_h].put()), >= 0);

        return false;
    }

    size = sizeof(hash);
    hr = ps->GetPrivateData(g_ps_lens_flare_0xE5427265.get_guid(), &size, &hash);
    if (SUCCEEDED(hr) && hash == g_ps_lens_flare_0xE5427265.get_hash()) {
        if (g_disable_lens_flare) {
            return true;
        }
        return false;
    }

    size = sizeof(hash);
    hr = ps->GetPrivateData(g_ps_starburst_0xB406D607.get_guid(), &size, &hash);
    if (SUCCEEDED(hr) && hash == g_ps_starburst_0xB406D607.get_hash()) {
        if (g_disable_starburst) {
            return true;
        }
        return false;
    }

    size = sizeof(hash);
    hr = ps->GetPrivateData(g_ps_starburst_and_lens_dirt_0x2AD953ED.get_guid(), &size, &hash);
    if (SUCCEEDED(hr) && hash == g_ps_starburst_and_lens_dirt_0x2AD953ED.get_hash()) {
        // Create PS.
        [[unlikely]] if (!g_managed_resources.pixel_shaders["starburst_and_lens_dirt_0x2AD953ED"_h]) {
            const std::string disable_lens_dirt = std::to_string((int)g_disable_lens_dirt);
            const std::string disable_starburst = std::to_string((int)g_disable_starburst);
            const std::array defines = {
                D3D_SHADER_MACRO{ "DISABLE_LENS_DIRT", disable_lens_dirt.c_str() },
                D3D_SHADER_MACRO{ "DISABLE_STARBURST", disable_starburst.c_str() },
                D3D_SHADER_MACRO{ nullptr, nullptr }
            };
            create_pixel_shader(g_device, g_managed_resources.pixel_shaders["starburst_and_lens_dirt_0x2AD953ED"_h].put(), L"Starburst_LensFlare_0x2AD953ED_ps.hlsl", "main", defines.data());
        }

        // Bindings.
        ctx->PSSetShader(g_managed_resources.pixel_shaders["starburst_and_lens_dirt_0x2AD953ED"_h].get(), nullptr, 0);

        return false;
    }

    return false;
}

static bool on_draw_indexed(reshade::api::command_list* cmd_list, uint32_t index_count, uint32_t instance_count, uint32_t first_index, int32_t vertex_offset, uint32_t first_instance)
{
    #if 0
    return false;
    #endif

    auto ctx = (ID3D11DeviceContext*)cmd_list->get_native();
    Com_ptr<ID3D11PixelShader> ps;
    ctx->PSGetShader(ps.put(), nullptr, nullptr);
    if (!ps) {
        return false;
    }

    #if DEV
    Com_ptr<ID3D11Device> device;
    ctx->GetDevice(device.put());
    assert(device == g_device);
    #endif

    uint32_t hash;
    UINT size;
    HRESULT hr;

    size = sizeof(hash);
    hr = ps->GetPrivateData(g_ps_downsample_0xD0DC2E58.get_guid(), &size, &hash);
    if (SUCCEEDED(hr) && hash == g_ps_downsample_0xD0DC2E58.get_hash()) {
        // Should be point, but the shader expects linear!
        Com_ptr<ID3D11SamplerState> smp_original;
        ctx->PSGetSamplers(1, 1, smp_original.put());

        // Create linear sampler.
        [[unlikely]] if (!g_managed_resources.samplers["linear_clamp"_h]) {
            create_sampler_linear_clamp(g_device, g_managed_resources.samplers["linear_clamp"_h].put());
        }

        // Bindings.
        ctx->PSSetSamplers(1, 1, &g_managed_resources.samplers["linear_clamp"_h]);

        cmd_list->draw_indexed(index_count, instance_count, first_index, vertex_offset, first_instance);

        // Restore.
        ctx->PSSetSamplers(1, 1, &smp_original);

        return true;
    }

    size = sizeof(hash);
    hr = ps->GetPrivateData(g_ps_fake_bloom_0x5E0A44B4.get_guid(), &size, &hash);
    if (SUCCEEDED(hr) && hash == g_ps_fake_bloom_0x5E0A44B4.get_hash()) {
        if (g_disable_fake_bloom) {
            return true;
        }
        return false;
    }

    size = sizeof(hash);
    hr = ps->GetPrivateData(g_ps_fake_bloom_0xFB0EE802.get_guid(), &size, &hash);
    if (SUCCEEDED(hr) && hash == g_ps_fake_bloom_0xFB0EE802.get_hash()) {
        if (g_disable_fake_bloom) {
            return true;
        }
        return false;
    }

    size = sizeof(hash);
    hr = ps->GetPrivateData(g_ps_bloom_prefilter_dof_0xC39285AF.get_guid(), &size, &hash);
    if (SUCCEEDED(hr) && hash == g_ps_bloom_prefilter_dof_0xC39285AF.get_hash()) {
        return on_ps_bloom_prefilter_dof(ctx, cmd_list, index_count, instance_count, first_index, vertex_offset, first_instance);
    }

    size = sizeof(hash);
    hr = ps->GetPrivateData(g_ps_bloom_prefilter_dof_0x6F4F1E8F.get_guid(), &size, &hash);
    if (SUCCEEDED(hr) && hash == g_ps_bloom_prefilter_dof_0x6F4F1E8F.get_hash()) {
        return on_ps_bloom_prefilter_dof(ctx, cmd_list, index_count, instance_count, first_index, vertex_offset, first_instance);
    }

    size = sizeof(hash);
    hr = ps->GetPrivateData(g_ps_bloom_prefilter_dof_0x9113DE68.get_guid(), &size, &hash);
    if (SUCCEEDED(hr) && hash == g_ps_bloom_prefilter_dof_0x9113DE68.get_hash()) {
        return on_ps_bloom_prefilter_dof(ctx, cmd_list, index_count, instance_count, first_index, vertex_offset, first_instance);
    }

    size = sizeof(hash);
    hr = ps->GetPrivateData(g_ps_bloom_prefilter_dof_0xAD03A911.get_guid(), &size, &hash);
    if (SUCCEEDED(hr) && hash == g_ps_bloom_prefilter_dof_0xAD03A911.get_hash()) {
        return on_ps_bloom_prefilter_dof(ctx, cmd_list, index_count, instance_count, first_index, vertex_offset, first_instance);
    }

    size = sizeof(hash);
    hr = ps->GetPrivateData(g_ps_tonemap_0x29D570D8.get_guid(), &size, &hash);
    if (SUCCEEDED(hr) && hash == g_ps_tonemap_0x29D570D8.get_hash()) {

        #if DEV
        // Primitive topology should be D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST.
        D3D11_PRIMITIVE_TOPOLOGY primitive_topology;
        ctx->IAGetPrimitiveTopology(&primitive_topology);
        if (primitive_topology != D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST) {
            log_debug("(0x29D570D8)The expected primitive topology wasn't what we expected it to be!");
        }

        // Sampler in slot 1 should be:
        // D3D11_FILTER_MIN_MAG_LINEAR_MIP_POINT
        // D3D11_TEXTURE_ADDRESS_CLAMP
        // MipLODBias 0, MinLOD 0, MaxLOD FLT_MAX
        // D3D11_COMPARISON_NEVER
        Com_ptr<ID3D11SamplerState> smp;
        ctx->PSGetSamplers(1, 1, smp.put());
        D3D11_SAMPLER_DESC smp_desc;
        smp->GetDesc(&smp_desc);
        if (smp_desc.Filter != D3D11_FILTER_MIN_MAG_LINEAR_MIP_POINT || smp_desc.AddressU != D3D11_TEXTURE_ADDRESS_CLAMP || smp_desc.AddressV != D3D11_TEXTURE_ADDRESS_CLAMP || smp_desc.AddressW != D3D11_TEXTURE_ADDRESS_CLAMP || smp_desc.MipLODBias != 0.0f || smp_desc.MinLOD != 0.0f || smp_desc.MaxLOD != D3D11_FLOAT32_MAX || smp_desc.ComparisonFunc != D3D11_COMPARISON_NEVER) {
            log_debug("(0x29D570D8)The expected sampler in the slot 1 wasn't what we expected it to be!");
        }
        #endif // DEV

        // Backup
        // 

        // Backup VS.
        Com_ptr<ID3D11VertexShader> vs_original;
        ctx->VSGetShader(vs_original.put(), nullptr, nullptr);

        // Backup PS.
        Com_ptr<ID3D11SamplerState> smp_original;
        ctx->PSGetSamplers(0, 1, smp_original.put());
        std::array<ID3D11ShaderResourceView*, 3> srvs_original;
        ctx->PSGetShaderResources(0, srvs_original.size(), srvs_original.data());

        // Backup Viewports.
        UINT num_viewports;
        ctx->RSGetViewports(&num_viewports, nullptr);
        std::vector<D3D11_VIEWPORT> viewports_original(num_viewports);
        ctx->RSGetViewports(&num_viewports, viewports_original.data());

        // Backup Blend.
        Com_ptr<ID3D11BlendState> blend_original;
        FLOAT blend_factor_original[4];
        UINT sample_mask_original;
        ctx->OMGetBlendState(blend_original.put(), blend_factor_original, &sample_mask_original);

        // Backup RTs.
        Com_ptr<ID3D11RenderTargetView> rtv_original;
        Com_ptr<ID3D11DepthStencilView> dsv_original;
        ctx->OMGetRenderTargets(1, rtv_original.put(), dsv_original.put());

        //

        // SMAA
        //

        // SMAAPrePass pass
        ////

        // Create VS.
        [[unlikely]] if (!g_managed_resources.vertex_shaders["fullscreen_triangle"_h]) {
            create_vertex_shader(g_device, g_managed_resources.vertex_shaders["fullscreen_triangle"_h].put(), L"FullscreenTriangle_vs.hlsl");
        }

        // Create PS.
        [[unlikely]] if (!g_managed_resources.pixel_shaders["smaa_pre_pass"_h]) {
            create_pixel_shader(g_device, g_managed_resources.pixel_shaders["smaa_pre_pass"_h].put(), L"SMAA_impl.hlsl", "smaa_pre_pass_ps", g_smaa_rt_metrics.get());
        }

        // Create RT and views.
        [[unlikely]] if (!g_managed_resources.render_target_views["smaa_srgb_scene"_h]) {
            D3D11_TEXTURE2D_DESC tex_desc = {};
            tex_desc.Width = g_swapchain_width;
            tex_desc.Height = g_swapchain_height;
            tex_desc.MipLevels = 1;
            tex_desc.ArraySize = 1;
            tex_desc.Format = DXGI_FORMAT_R16G16B16A16_FLOAT;
            tex_desc.SampleDesc.Count = 1;
            tex_desc.BindFlags = D3D11_BIND_SHADER_RESOURCE | D3D11_BIND_RENDER_TARGET;
            Com_ptr<ID3D11Texture2D> tex;
            ensure(g_device->CreateTexture2D(&tex_desc, nullptr, tex.put()), >= 0);
            ensure(g_device->CreateRenderTargetView(tex.get(), nullptr, g_managed_resources.render_target_views["smaa_srgb_scene"_h].put()), >= 0);
            ensure(g_device->CreateShaderResourceView(tex.get(), nullptr, g_managed_resources.shader_resource_views["smaa_srgb_scene"_h].put()), >= 0);
        }

        // Bindings.
        ctx->OMSetRenderTargets(1, &g_managed_resources.render_target_views["smaa_srgb_scene"_h], nullptr);
        ctx->VSSetShader(g_managed_resources.vertex_shaders["fullscreen_triangle"_h].get(), nullptr, 0);
        ctx->PSSetShader(g_managed_resources.pixel_shaders["smaa_pre_pass"_h].get(), nullptr, 0);

        ctx->Draw(3, 0);

        ////

        // SMAAEdgeDetection pass
        ////

        // Create VS.
        [[unlikely]] if (!g_managed_resources.vertex_shaders["smaa_edge_detection"_h]) {
            create_vertex_shader(g_device, g_managed_resources.vertex_shaders["smaa_edge_detection"_h].put(), L"SMAA_impl.hlsl", "smaa_edge_detection_vs", g_smaa_rt_metrics.get());
        }

        // Create PS.
        [[unlikely]] if (!g_managed_resources.pixel_shaders["smaa_edge_detection"_h]) {
            create_pixel_shader(g_device, g_managed_resources.pixel_shaders["smaa_edge_detection"_h].put(), L"SMAA_impl.hlsl", "smaa_edge_detection_ps", g_smaa_rt_metrics.get());
        }

        // Create point sampler.
        [[unlikely]] if (!g_managed_resources.samplers["point_clamp"_h]) {
            create_sampler_point_clamp(g_device, g_managed_resources.samplers["point_clamp"_h].put());
        }

        // Create DS.
        [[unlikely]] if (!g_managed_resources.depth_stencils["smaa_disable_depth_replace_stencil"_h]) {
            CD3D11_DEPTH_STENCIL_DESC desc(D3D11_DEFAULT);
            desc.DepthEnable = FALSE;
            desc.StencilEnable = TRUE;
            desc.FrontFace.StencilPassOp = D3D11_STENCIL_OP_REPLACE;
            ensure(g_device->CreateDepthStencilState(&desc, g_managed_resources.depth_stencils["smaa_disable_depth_replace_stencil"_h].put()), >= 0);
        }

        // Create DSV.
        [[unlikely]] if (!g_managed_resources.depth_stencil_views["smaa_dsv"_h]) {
            D3D11_TEXTURE2D_DESC tex_desc = {};
            tex_desc.Width = g_swapchain_width;
            tex_desc.Height = g_swapchain_height;
            tex_desc.MipLevels = 1;
            tex_desc.ArraySize = 1;
            tex_desc.Format = DXGI_FORMAT_D24_UNORM_S8_UINT;
            tex_desc.SampleDesc.Count = 1;
            tex_desc.BindFlags = D3D11_BIND_DEPTH_STENCIL;
            Com_ptr<ID3D11Texture2D> tex;
            ensure(g_device->CreateTexture2D(&tex_desc, nullptr, tex.put()), >= 0);
            ensure(g_device->CreateDepthStencilView(tex.get(), nullptr, g_managed_resources.depth_stencil_views["smaa_dsv"_h].put()), >= 0);
        }

        // Create RT and views.
        [[unlikely]] if (!g_managed_resources.render_target_views["smaa_edge_detection"_h]) {
            D3D11_TEXTURE2D_DESC tex_desc = {};
            tex_desc.Width = g_swapchain_width;
            tex_desc.Height = g_swapchain_height;
            tex_desc.MipLevels = 1;
            tex_desc.ArraySize = 1;
            tex_desc.Format = DXGI_FORMAT_R8G8_UNORM;
            tex_desc.SampleDesc.Count = 1;
            tex_desc.BindFlags = D3D11_BIND_SHADER_RESOURCE | D3D11_BIND_RENDER_TARGET;
            Com_ptr<ID3D11Texture2D> tex;
            ensure(g_device->CreateTexture2D(&tex_desc, nullptr, tex.put()), >= 0);
            ensure(g_device->CreateRenderTargetView(tex.get(), nullptr, g_managed_resources.render_target_views["smaa_edge_detection"_h].put()), >= 0);
            ensure(g_device->CreateShaderResourceView(tex.get(), nullptr, g_managed_resources.shader_resource_views["smaa_edge_detection"_h].put()), >= 0);
        }

        // Bindings.
        ctx->OMSetDepthStencilState(g_managed_resources.depth_stencils["smaa_disable_depth_replace_stencil"_h].get(), 1);
        ctx->OMSetRenderTargets(1, &g_managed_resources.render_target_views["smaa_edge_detection"_h], g_managed_resources.depth_stencil_views["smaa_dsv"_h].get());
        ctx->VSSetShader(g_managed_resources.vertex_shaders["smaa_edge_detection"_h].get(), nullptr, 0);
        ctx->PSSetShader(g_managed_resources.pixel_shaders["smaa_edge_detection"_h].get(), nullptr, 0);
        ctx->PSSetSamplers(0, 1, &g_managed_resources.samplers["point_clamp"_h]);
        const std::array ps_srvs_smaa_edge_detection = { g_managed_resources.shader_resource_views["smaa_srgb_scene"_h].get(), g_managed_resources.shader_resource_views["depth"_h].get() };
        ctx->PSSetShaderResources(0, ps_srvs_smaa_edge_detection.size(), ps_srvs_smaa_edge_detection.data());

        ctx->ClearRenderTargetView(g_managed_resources.render_target_views["smaa_edge_detection"_h].get(), g_smaa_clear_color);
        ctx->ClearDepthStencilView(g_managed_resources.depth_stencil_views["smaa_dsv"_h].get(), D3D11_CLEAR_STENCIL, 1.0f, 0);
        ctx->Draw(3, 0);

        //

        // SMAABlendingWeightCalculation pass
        ////

        // Create VS.
        [[unlikely]] if (!g_managed_resources.vertex_shaders["smaa_blending_weight_calculation"_h]) {
            create_vertex_shader(g_device, g_managed_resources.vertex_shaders["smaa_blending_weight_calculation"_h].put(), L"SMAA_impl.hlsl", "smaa_blending_weight_calculation_vs", g_smaa_rt_metrics.get());
        }

        // Create PS.
        [[unlikely]] if (!g_managed_resources.pixel_shaders["smaa_blending_weight_calculation"_h]) {
            create_pixel_shader(g_device, g_managed_resources.pixel_shaders["smaa_blending_weight_calculation"_h].put(), L"SMAA_impl.hlsl", "smaa_blending_weight_calculation_ps", g_smaa_rt_metrics.get());
        }

        // Create area texture.
        [[unlikely]] if (!g_managed_resources.shader_resource_views["smaa_area_tex"_h]) {
            D3D11_TEXTURE2D_DESC desc = {};
            desc.Width = AREATEX_WIDTH;
            desc.Height = AREATEX_HEIGHT;
            desc.MipLevels = 1;
            desc.ArraySize = 1;
            desc.Format = DXGI_FORMAT_R8G8_UNORM;
            desc.SampleDesc.Count = 1;
            desc.Usage = D3D11_USAGE_IMMUTABLE;
            desc.BindFlags = D3D11_BIND_SHADER_RESOURCE;
            D3D11_SUBRESOURCE_DATA subresource_data = {};
            subresource_data.pSysMem = areaTexBytes;
            subresource_data.SysMemPitch = AREATEX_PITCH;
            Com_ptr<ID3D11Texture2D> tex;
            ensure(g_device->CreateTexture2D(&desc, &subresource_data, tex.put()), >= 0);
            ensure(g_device->CreateShaderResourceView(tex.get(), nullptr, g_managed_resources.shader_resource_views["smaa_area_tex"_h].put()), >= 0);
        }

        // Create search texture.
        [[unlikely]] if (!g_managed_resources.shader_resource_views["smaa_search_tex"_h]) {
            D3D11_TEXTURE2D_DESC desc = {};
            desc.Width = SEARCHTEX_WIDTH;
            desc.Height = SEARCHTEX_HEIGHT;
            desc.MipLevels = 1;
            desc.ArraySize = 1;
            desc.Format = DXGI_FORMAT_R8_UNORM;
            desc.SampleDesc.Count = 1;
            desc.Usage = D3D11_USAGE_IMMUTABLE;
            desc.BindFlags = D3D11_BIND_SHADER_RESOURCE;
            D3D11_SUBRESOURCE_DATA subresource_data = {};
            subresource_data.pSysMem = searchTexBytes;
            subresource_data.SysMemPitch = SEARCHTEX_PITCH;
            Com_ptr<ID3D11Texture2D> tex;
            ensure(g_device->CreateTexture2D(&desc, &subresource_data, tex.put()), >= 0);
            ensure(g_device->CreateShaderResourceView(tex.get(), nullptr, g_managed_resources.shader_resource_views["smaa_search_tex"_h].put()), >= 0);
        }

        // Create DS.
        [[unlikely]] if (!g_managed_resources.depth_stencils["smaa_disable_depth_use_stencil"_h]) {
            CD3D11_DEPTH_STENCIL_DESC desc(D3D11_DEFAULT);
            desc.DepthEnable = FALSE;
            desc.StencilEnable = TRUE;
            desc.FrontFace.StencilFunc = D3D11_COMPARISON_EQUAL;
            ensure(g_device->CreateDepthStencilState(&desc, g_managed_resources.depth_stencils["smaa_disable_depth_use_stencil"_h].put()), >= 0);
        }

        // Create RT and views.
        [[unlikely]] if (!g_managed_resources.render_target_views["smaa_blending_weight_calculation"_h]) {
            D3D11_TEXTURE2D_DESC tex_desc = {};
            tex_desc.Width = g_swapchain_width;
            tex_desc.Height = g_swapchain_height;
            tex_desc.MipLevels = 1;
            tex_desc.ArraySize = 1;
            tex_desc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
            tex_desc.SampleDesc.Count = 1;
            tex_desc.BindFlags = D3D11_BIND_SHADER_RESOURCE | D3D11_BIND_RENDER_TARGET;
            Com_ptr<ID3D11Texture2D> tex;
            ensure(g_device->CreateTexture2D(&tex_desc, nullptr, tex.put()), >= 0);
            ensure(g_device->CreateRenderTargetView(tex.get(), nullptr, g_managed_resources.render_target_views["smaa_blending_weight_calculation"_h].put()), >= 0);
            ensure(g_device->CreateShaderResourceView(tex.get(), nullptr, g_managed_resources.shader_resource_views["smaa_blending_weight_calculation"_h].put()), >= 0);
        }

        // Bindings.
        ctx->OMSetDepthStencilState(g_managed_resources.depth_stencils["smaa_disable_depth_use_stencil"_h].get(), 1);
        ctx->OMSetRenderTargets(1, &g_managed_resources.render_target_views["smaa_blending_weight_calculation"_h], g_managed_resources.depth_stencil_views["smaa_dsv"_h].get());
        ctx->VSSetShader(g_managed_resources.vertex_shaders["smaa_blending_weight_calculation"_h].get(), nullptr, 0);
        ctx->PSSetShader(g_managed_resources.pixel_shaders["smaa_blending_weight_calculation"_h].get(), nullptr, 0);
        const std::array ps_srvs_smaa_blending_weight_calculation = { g_managed_resources.shader_resource_views["smaa_edge_detection"_h].get(), g_managed_resources.shader_resource_views["smaa_area_tex"_h].get(), g_managed_resources.shader_resource_views["smaa_search_tex"_h].get() };
        ctx->PSSetShaderResources(0, ps_srvs_smaa_blending_weight_calculation.size(), ps_srvs_smaa_blending_weight_calculation.data());

        ctx->ClearRenderTargetView(g_managed_resources.render_target_views["smaa_blending_weight_calculation"_h].get(), g_smaa_clear_color);
        ctx->Draw(3, 0);

        ////

        // SMAANeighborhoodBlending pass
        ////

        // Create VS.
        [[unlikely]] if (!g_managed_resources.vertex_shaders["smaa_neighborhood_blending"_h]) {
            create_vertex_shader(g_device, g_managed_resources.vertex_shaders["smaa_neighborhood_blending"_h].put(), L"SMAA_impl.hlsl", "smaa_neighborhood_blending_vs", g_smaa_rt_metrics.get());
        }

        // Create PS.
        [[unlikely]] if (!g_managed_resources.pixel_shaders["smaa_neighborhood_blending"_h]) {
            create_pixel_shader(g_device, g_managed_resources.pixel_shaders["smaa_neighborhood_blending"_h].put(), L"SMAA_impl.hlsl", "smaa_neighborhood_blending_ps", g_smaa_rt_metrics.get());
        }

        // Create RT and views.
        [[unlikely]] if (!g_managed_resources.render_target_views["smaa_neighborhood_blending"_h]) {
            D3D11_TEXTURE2D_DESC tex_desc = {};
            tex_desc.Width = g_swapchain_width;
            tex_desc.Height = g_swapchain_height;
            tex_desc.MipLevels = 1;
            tex_desc.ArraySize = 1;
            tex_desc.Format = DXGI_FORMAT_R16G16B16A16_FLOAT;
            tex_desc.SampleDesc.Count = 1;
            tex_desc.BindFlags = D3D11_BIND_SHADER_RESOURCE | D3D11_BIND_RENDER_TARGET;
            Com_ptr<ID3D11Texture2D> tex;
            ensure(g_device->CreateTexture2D(&tex_desc, nullptr, tex.put()), >= 0);
            ensure(g_device->CreateRenderTargetView(tex.get(), nullptr, g_managed_resources.render_target_views["smaa_neighborhood_blending"_h].put()), >= 0);
            ensure(g_device->CreateShaderResourceView(tex.get(), nullptr, g_managed_resources.shader_resource_views["smaa_neighborhood_blending"_h].put()), >= 0);
        }

        // Bindings.
        ctx->OMSetRenderTargets(1, &g_managed_resources.render_target_views["smaa_neighborhood_blending"_h], nullptr);
        ctx->VSSetShader(g_managed_resources.vertex_shaders["smaa_neighborhood_blending"_h].get(), nullptr, 0);
        ctx->PSSetShader(g_managed_resources.pixel_shaders["smaa_neighborhood_blending"_h].get(), nullptr, 0);
        const std::array ps_srvs_neighborhood_blending = { srvs_original[0], g_managed_resources.shader_resource_views["smaa_blending_weight_calculation"_h].get() };
        ctx->PSSetShaderResources(0, ps_srvs_neighborhood_blending.size(), ps_srvs_neighborhood_blending.data());

        ctx->Draw(3, 0);

        ////

        //

        // Bloom
        //

        // Create MIPs and views.
        ////

        const UINT y_mip0_width = g_swapchain_width >> 1;
        const UINT y_mip0_height = g_swapchain_height >> 1;

        // Create Y MIPs and views.
        [[unlikely]] if (!g_rtv_bloom_mips_y[0]) {
            D3D11_TEXTURE2D_DESC tex_desc = {};
            tex_desc.Width = y_mip0_width;
            tex_desc.Height = y_mip0_height;
            tex_desc.MipLevels = g_bloom_nmips;
            tex_desc.ArraySize = 1;
            tex_desc.Format = DXGI_FORMAT_R16G16B16A16_FLOAT;
            tex_desc.SampleDesc.Count = 1;
            tex_desc.BindFlags = D3D11_BIND_SHADER_RESOURCE | D3D11_BIND_RENDER_TARGET;
            Com_ptr<ID3D11Texture2D> tex;
            ensure(g_device->CreateTexture2D(&tex_desc, nullptr, tex.put()), >= 0);
            D3D11_RENDER_TARGET_VIEW_DESC rtv_desc = {};
            rtv_desc.Format = tex_desc.Format;
            rtv_desc.ViewDimension = D3D11_RTV_DIMENSION_TEXTURE2D;
            D3D11_SHADER_RESOURCE_VIEW_DESC srv_desc = {};
            srv_desc.Format = tex_desc.Format;
            srv_desc.ViewDimension = D3D11_SRV_DIMENSION_TEXTURE2D;
            srv_desc.Texture2D.MipLevels = 1;
            for (UINT i = 0; i < g_bloom_nmips; ++i) {
                rtv_desc.Texture2D.MipSlice = i;
                ensure(g_device->CreateRenderTargetView(tex.get(), &rtv_desc, &g_rtv_bloom_mips_y[i]), >= 0);
                srv_desc.Texture2D.MostDetailedMip = i;
                ensure(g_device->CreateShaderResourceView(tex.get(), &srv_desc, &g_srv_bloom_mips_y[i]), >= 0);
            }
        }

        const UINT x_mip0_width = g_swapchain_width >> 1;
        const UINT x_mip0_height = g_swapchain_height;

        // Create X MIPs and views.
        [[unlikely]] if (!g_rtv_bloom_mips_x[0]) {
            D3D11_TEXTURE2D_DESC tex_desc = {};
            tex_desc.Width = x_mip0_width;
            tex_desc.Height = x_mip0_height;
            tex_desc.MipLevels = g_bloom_nmips;
            tex_desc.ArraySize = 1;
            tex_desc.Format = DXGI_FORMAT_R16G16B16A16_FLOAT;
            tex_desc.SampleDesc.Count = 1;
            tex_desc.BindFlags = D3D11_BIND_SHADER_RESOURCE | D3D11_BIND_RENDER_TARGET;
            Com_ptr<ID3D11Texture2D> tex;
            ensure(g_device->CreateTexture2D(&tex_desc, nullptr, tex.put()), >= 0);
            D3D11_RENDER_TARGET_VIEW_DESC rtv_desc = {};
            rtv_desc.Format = tex_desc.Format;
            rtv_desc.ViewDimension = D3D11_RTV_DIMENSION_TEXTURE2D;
            D3D11_SHADER_RESOURCE_VIEW_DESC srv_desc = {};
            srv_desc.Format = tex_desc.Format;
            srv_desc.ViewDimension = D3D11_SRV_DIMENSION_TEXTURE2D;
            srv_desc.Texture2D.MipLevels = 1;
            for (UINT i = 0; i < g_bloom_nmips; ++i) {
                rtv_desc.Texture2D.MipSlice = i;
                ensure(g_device->CreateRenderTargetView(tex.get(), &rtv_desc, &g_rtv_bloom_mips_x[i]), >= 0);
                srv_desc.Texture2D.MostDetailedMip = i;
                ensure(g_device->CreateShaderResourceView(tex.get(), &srv_desc, &g_srv_bloom_mips_x[i]), >= 0);
            }
        }

        ////

        // Prefilter + downsample pass
        ////

        // Create PS.
        [[unlikely]] if (!g_managed_resources.pixel_shaders["bloom_downsample"_h]) {
            create_pixel_shader(g_device, g_managed_resources.pixel_shaders["bloom_downsample"_h].put(), L"Bloom_impl.hlsl", "downsample_ps");
        }

        // Create PS.
        [[unlikely]] if (!g_managed_resources.pixel_shaders["bloom_downsample_and_threshold"_h]) {
            static constexpr D3D_SHADER_MACRO defines[] = {
                { "THRESHOLD", "1" },
                { nullptr, nullptr }
            };
            create_pixel_shader(g_device, g_managed_resources.pixel_shaders["bloom_downsample_and_threshold"_h].put(), L"Bloom_impl.hlsl", "downsample_ps", defines);
        }

        // Create CB.
        [[unlikely]] if (!g_cb) {
            create_constant_buffer(g_device, sizeof(g_cb_data), g_cb.put());
        }

        D3D11_VIEWPORT viewport_x = {};
        viewport_x.Width = x_mip0_width;
        viewport_x.Height = x_mip0_height;

        // Update CB.
        g_cb_data.src_size = float2(g_swapchain_width, g_swapchain_height);
        g_cb_data.inv_src_size = float2(1.0f / g_cb_data.src_size.x, 1.0f / g_cb_data.src_size.y);
        g_cb_data.axis = float2(1.0f, 0.0f);
        g_cb_data.sigma = from_standard_sigma(g_bloom_sigmas[0]);
        g_cb_data.radius = std::ceil(3.0f * g_bloom_sigmas[0]);
        update_constant_buffer(ctx, g_cb.get(), &g_cb_data, sizeof(g_cb_data));

        // Bindings.
        ctx->OMSetRenderTargets(1, &g_rtv_bloom_mips_x[0], nullptr);
        ctx->VSSetShader(g_managed_resources.vertex_shaders["fullscreen_triangle"_h].get(), nullptr, 0);
        ctx->PSSetShader(g_managed_resources.pixel_shaders["bloom_downsample"_h].get(), nullptr, 0);
        const std::array ps_cbs = { g_managed_resources.buffers["cb_bloom"_h].get(), g_cb.get() };
        ctx->PSSetConstantBuffers(14 - ps_cbs.size(), ps_cbs.size(), ps_cbs.data());
        ctx->PSSetShaderResources(0, 1, &srvs_original[0]);
        ctx->RSSetViewports(1, &viewport_x);

        // Draw X pass.
        ctx->Draw(3, 0);

        std::vector<D3D11_VIEWPORT> viewports_y(g_bloom_nmips);
        viewports_y[0].Width = y_mip0_width;
        viewports_y[0].Height = y_mip0_height;

        // Update CB.
        g_cb_data.src_size = float2(x_mip0_width, x_mip0_height);
        g_cb_data.inv_src_size = float2(1.0f / g_cb_data.src_size.x, 1.0f / g_cb_data.src_size.y);
        g_cb_data.axis = float2(0.0f, 1.0f);
        update_constant_buffer(ctx, g_cb.get(), &g_cb_data, sizeof(g_cb_data));

        // Bindings.
        ctx->OMSetRenderTargets(1, &g_rtv_bloom_mips_y[0], nullptr);
        ctx->PSSetShader(g_managed_resources.pixel_shaders["bloom_downsample_and_threshold"_h].get(), nullptr, 0);
        ctx->PSSetShaderResources(0, 1, &g_srv_bloom_mips_x[0]);
        ctx->RSSetViewports(1, &viewports_y[0]);

        // Draw Y pass.
        ctx->Draw(3, 0);

        ////

        // Downsample passes
        ////

        // Bindings.
        ctx->PSSetShader(g_managed_resources.pixel_shaders["bloom_downsample"_h].get(), nullptr, 0);

        // Render downsample passes.
        for (UINT i = 1; i < g_bloom_nmips; ++i) {
            viewport_x.Width = std::max(1u, x_mip0_width >> i);
            viewport_x.Height = std::max(1u, x_mip0_height >> i);

            // Update CB.
            g_cb_data.src_size = float2(viewports_y[i - 1u].Width, viewports_y[i - 1u].Height);
            g_cb_data.axis = float2(1.0f, 0.0f);
            g_cb_data.inv_src_size = float2(1.0f / g_cb_data.src_size.x, 1.0f / g_cb_data.src_size.y);
            g_cb_data.sigma = from_standard_sigma(g_bloom_sigmas[i]);
            g_cb_data.radius = std::ceil(3.0f * g_bloom_sigmas[i]);
            update_constant_buffer(ctx, g_cb.get(), &g_cb_data, sizeof(g_cb_data));

            // Bindings.
            ctx->OMSetRenderTargets(1, &g_rtv_bloom_mips_x[i], nullptr);
            ctx->PSSetShaderResources(0, 1, &g_srv_bloom_mips_y[i - 1u]);
            ctx->RSSetViewports(1, &viewport_x);

            // Draw X pass.
            ctx->Draw(3, 0);

            viewports_y[i].Width = std::max(1u, y_mip0_width >> i);
            viewports_y[i].Height = std::max(1u, y_mip0_height >> i);

            // Update CB.
            g_cb_data.src_size = float2(viewport_x.Width, viewport_x.Height);
            g_cb_data.axis = float2(0.0f, 1.0f);
            g_cb_data.inv_src_size = float2(1.0f / g_cb_data.src_size.x, 1.0f / g_cb_data.src_size.y);
            update_constant_buffer(ctx, g_cb.get(), &g_cb_data, sizeof(g_cb_data));

            // Bindings.
            ctx->OMSetRenderTargets(1, &g_rtv_bloom_mips_y[i], nullptr);
            ctx->PSSetShaderResources(0, 1, &g_srv_bloom_mips_x[i]);
            ctx->RSSetViewports(1, &viewports_y[i]);

            // Draw Y pass.
            ctx->Draw(3, 0);
        }

        ////

        // Upsample passes
        ////

        // Create PS.
        [[unlikely]] if (!g_managed_resources.pixel_shaders["bloom_upsample"_h]) {
            create_pixel_shader(g_device, g_managed_resources.pixel_shaders["bloom_upsample"_h].put(), L"Bloom_impl.hlsl", "upsample_ps");
        }

        // Create blend.
        [[unlikely]] if (!g_managed_resources.blends["bloom"_h]) {
            CD3D11_BLEND_DESC desc(D3D11_DEFAULT);
            desc.RenderTarget[0].BlendEnable = TRUE;
            desc.RenderTarget[0].SrcBlend = D3D11_BLEND_BLEND_FACTOR;
            desc.RenderTarget[0].DestBlend = D3D11_BLEND_BLEND_FACTOR;
            ensure(g_device->CreateBlendState(&desc, g_managed_resources.blends["bloom"_h].put()), >= 0);
        }

        // If both dst and src are D3D11_BLEND_BLEND_FACTOR
        // factor of 0.5 is enegrgy preserving.
        static constexpr FLOAT bloom_blend_factor[] = { 0.5f, 0.5f, 0.5f, 0.5f };

        // Bindings.
        ctx->PSSetShader(g_managed_resources.pixel_shaders["bloom_upsample"_h].get(), nullptr, 0);
        ctx->OMSetBlendState(g_managed_resources.blends["bloom"_h].get(), bloom_blend_factor, UINT_MAX);

        for (uint32_t i = g_bloom_nmips - 1u; i > 0u; --i) {
            // Update CB.
            g_cb_data.src_size = float2(viewports_y[i].Width, viewports_y[i].Height);
            g_cb_data.inv_src_size = float2(1.0f / g_cb_data.src_size.x, 1.0f / g_cb_data.src_size.y);
            update_constant_buffer(ctx, g_cb.get(), &g_cb_data, sizeof(g_cb_data));

            // Bindings.
            ctx->OMSetRenderTargets(1, &g_rtv_bloom_mips_y[i - 1u], nullptr);
            ctx->PSSetShaderResources(0, 1, &g_srv_bloom_mips_y[i]);
            ctx->RSSetViewports(1, &viewports_y[i - 1u]);

            ctx->Draw(3, 0);
        }

        //

        // Tonemap_0x29D570D8 pass
        //

        // Create PS.
        [[unlikely]] if (!g_managed_resources.pixel_shaders["tonemap_0x29D570D8"_h]) {
            const std::string bloom_intensity_val = std::to_string(g_bloom_intensity);

            #if DEV
            const std::string original_tonemap_val = std::to_string((int)(g_original_tonemap));
            #endif

            const std::array defines = {
                D3D_SHADER_MACRO{ "BLOOM_INTENSITY", bloom_intensity_val.c_str() },

                #if DEV
                D3D_SHADER_MACRO{ "ORIGINAL_TONEMAP", original_tonemap_val.c_str() },
                #endif

                D3D_SHADER_MACRO{ nullptr, nullptr }
            };
            create_pixel_shader(g_device, g_managed_resources.pixel_shaders["tonemap_0x29D570D8"_h].put(), L"Tonemap_0x29D570D8_ps.hlsl", "main", defines.data());
        }

        // Create RT and views.
        [[unlikely]] if (!g_managed_resources.render_target_views["tonemap_0x29D570D8"_h]) {
            D3D11_TEXTURE2D_DESC tex_desc = {};
            tex_desc.Width = g_swapchain_width;
            tex_desc.Height = g_swapchain_height;
            tex_desc.MipLevels = 1;
            tex_desc.ArraySize = 1;
            tex_desc.Format = DXGI_FORMAT_R16G16B16A16_UNORM;
            tex_desc.SampleDesc.Count = 1;
            tex_desc.BindFlags = D3D11_BIND_SHADER_RESOURCE | D3D11_BIND_RENDER_TARGET;
            Com_ptr<ID3D11Texture2D> tex;
            ensure(g_device->CreateTexture2D(&tex_desc, nullptr, tex.put()), >= 0);
            ensure(g_device->CreateRenderTargetView(tex.get(), nullptr, g_managed_resources.render_target_views["tonemap_0x29D570D8"_h].put()), >= 0);
            ensure(g_device->CreateShaderResourceView(tex.get(), nullptr, g_managed_resources.shader_resource_views["tonemap_0x29D570D8"_h].put()), >= 0);
        }

        // Bindings.
        ctx->OMSetBlendState(blend_original.get(), blend_factor_original, sample_mask_original);
        ctx->OMSetRenderTargets(1, &g_managed_resources.render_target_views["tonemap_0x29D570D8"_h], nullptr);
        ctx->VSSetShader(vs_original.get(), nullptr, 0);
        ctx->PSSetShader(g_managed_resources.pixel_shaders["tonemap_0x29D570D8"_h].get(), nullptr, 0);
        ctx->PSSetSamplers(0, 1, &smp_original);
        const std::array ps_srvs_restore = { g_managed_resources.shader_resource_views["smaa_neighborhood_blending"_h].get(), srvs_original[1], srvs_original[2], g_srv_bloom_mips_y[0] };
        ctx->PSSetShaderResources(0, ps_srvs_restore.size(), ps_srvs_restore.data());
        ctx->RSSetViewports(viewports_original.size(), viewports_original.data());

        cmd_list->draw_indexed(index_count, instance_count, first_index, vertex_offset, first_instance);

        //

        // PreUI pass
        //

        // Create PS.
        [[unlikely]] if (!g_managed_resources.pixel_shaders["pre_ui"_h]) {
            const std::string amd_ffx_cas_sharpness_str = std::to_string(g_amd_ffx_cas_sharpness);
            const std::string amd_ffx_lfga_amount_str = std::to_string(g_amd_ffx_lfga_amount);
            const D3D_SHADER_MACRO defines[] = {
                { "SHARPNESS", amd_ffx_cas_sharpness_str.c_str() },
                { "AMOUNT", amd_ffx_lfga_amount_str.c_str() },
                { nullptr, nullptr }
            };
            create_pixel_shader(g_device, g_managed_resources.pixel_shaders["pre_ui"_h].put(), L"PreUI_ps.hlsl", "main", defines);
        }

        // Update the constant buffer.
        // We need to limit the temporal grain update rate, otherwise grain will flicker.
        constexpr double update_rate = 64.0;
        constexpr uint32_t pattern_lenght = 1024;
        constexpr auto interval = std::chrono::duration_cast<std::chrono::high_resolution_clock::duration>(std::chrono::duration<double>(1.0 / update_rate));
        static auto last_update = std::chrono::high_resolution_clock::now();
        const auto now = std::chrono::high_resolution_clock::now();
        if (now - last_update >= interval) {
            ++g_cb_data.noise_index;
            if (g_cb_data.noise_index >= pattern_lenght) {
                g_cb_data.noise_index = 0;
            }
            update_constant_buffer(ctx, g_cb.get(), &g_cb_data, sizeof(g_cb_data));
            last_update += interval;
        }

        // Bindings.
        ctx->OMSetRenderTargets(1, &rtv_original, nullptr);
        ctx->VSSetShader(g_managed_resources.vertex_shaders["fullscreen_triangle"_h].get(), nullptr, 0);
        ctx->PSSetShader(g_managed_resources.pixel_shaders["pre_ui"_h].get(), nullptr, 0);
        ctx->PSSetShaderResources(0, 1, &g_managed_resources.shader_resource_views["tonemap_0x29D570D8"_h]);

        ctx->Draw(3, 0);

        //

        release_com_array(srvs_original);

        return true;
    }

    // We can't just skip FXAA cause it will be the first draw to backbuffer if enabeled.
    size = sizeof(hash);
    hr = ps->GetPrivateData(g_ps_fxaa_0x27BD2A2E.get_guid(), &size, &hash);
    if (SUCCEEDED(hr) && hash == g_ps_fxaa_0x27BD2A2E.get_hash()) {
        Com_ptr<ID3D11Device> device;
        ctx->GetDevice(device.put());

        #if DEV && SHOW_AO
        ctx->PSSetShaderResources(0, 1, &g_managed_resources.shader_resource_views["ao"_h]);
        #endif

        // Create VS.
        [[unlikely]] if (!g_managed_resources.vertex_shaders["fullscreen_triangle"_h]) {
            create_vertex_shader(g_device, g_managed_resources.vertex_shaders["fullscreen_triangle"_h].put(), L"FullscreenTriangle_vs.hlsl");
        }

        // Create PS.
        [[unlikely]] if (!g_managed_resources.pixel_shaders["copy"_h]) {
            create_pixel_shader(g_device, g_managed_resources.pixel_shaders["copy"_h].put(), L"Copy_ps.hlsl");
        }

        // Bindings.
        ctx->VSSetShader(g_managed_resources.vertex_shaders["fullscreen_triangle"_h].get(), nullptr, 0);
        ctx->PSSetShader(g_managed_resources.pixel_shaders["copy"_h].get(), nullptr, 0);

        ctx->Draw(3, 0);

        return true;
    }

    return false;
}

static bool on_dispatch(reshade::api::command_list* cmd_list, uint32_t group_count_x, uint32_t group_count_y, uint32_t group_count_z)
{
    #if 0
    return false;
    #endif

    auto ctx = (ID3D11DeviceContext*)cmd_list->get_native();
    Com_ptr<ID3D11ComputeShader> cs;
    ctx->CSGetShader(cs.put(), nullptr, nullptr);

    #if DEV
    Com_ptr<ID3D11Device> device;
    ctx->GetDevice(device.put());
    assert(device == g_device);
    #endif

    uint32_t hash;
    UINT size;
    HRESULT hr;

    size = sizeof(hash);
    hr = cs->GetPrivateData(g_cs_ao_main_high_0x1E7B9941.get_guid(), &size, &hash);
    if (SUCCEEDED(hr) && hash == g_cs_ao_main_high_0x1E7B9941.get_hash()) {
        draw_xe_gtao(ctx);
        return true;
    }

    size = sizeof(hash);
    hr = cs->GetPrivateData(g_cs_ao_main_ultra_0x348372D0.get_guid(), &size, &hash);
    if (SUCCEEDED(hr) && hash == g_cs_ao_main_ultra_0x348372D0.get_hash()) {
        draw_xe_gtao(ctx);
        return true;
    }

    size = sizeof(hash);
    hr = cs->GetPrivateData(g_cs_ao_denoise1_0xF6ED18D8.get_guid(), &size, &hash);
    if (SUCCEEDED(hr) && hash == g_cs_ao_denoise1_0xF6ED18D8.get_hash()) {
        return true;
    }

    size = sizeof(hash);
    hr = cs->GetPrivateData(g_cs_ao_denoise2_0xBA9A4DB1.get_guid(), &size, &hash);
    if (SUCCEEDED(hr) && hash == g_cs_ao_denoise2_0xBA9A4DB1.get_hash()) {
        return true;
    }

    return false;
}

static void on_init_pipeline(reshade::api::device* device, reshade::api::pipeline_layout layout, uint32_t subobject_count, const reshade::api::pipeline_subobject* subobjects, reshade::api::pipeline pipeline)
{
    for (uint32_t i = 0; i < subobject_count; ++i) {
        if (subobjects[i].type == reshade::api::pipeline_subobject_type::pixel_shader) {
            auto desc = (reshade::api::shader_desc*)subobjects[i].data;
            const auto hash = compute_crc32((const uint8_t*)desc->code, desc->code_size);
            switch (hash) {
                case g_ps_depth_copy_0x496E549B.get_hash():
                    ensure(((ID3D11PixelShader*)pipeline.handle)->SetPrivateData(g_ps_depth_copy_0x496E549B.get_guid(), sizeof(g_ps_depth_copy_0x496E549B.get_hash()), &g_ps_depth_copy_0x496E549B.get_hash()), >= 0);
                    break;
                case g_ps_tonemap_0x29D570D8.get_hash():
                    ensure(((ID3D11PixelShader*)pipeline.handle)->SetPrivateData(g_ps_tonemap_0x29D570D8.get_guid(), sizeof(g_ps_tonemap_0x29D570D8.get_hash()), &g_ps_tonemap_0x29D570D8.get_hash()), >= 0);
                    break;
                case g_ps_fxaa_0x27BD2A2E.get_hash():
                    ensure(((ID3D11PixelShader*)pipeline.handle)->SetPrivateData(g_ps_fxaa_0x27BD2A2E.get_guid(), sizeof(g_ps_fxaa_0x27BD2A2E.get_hash()), &g_ps_fxaa_0x27BD2A2E.get_hash()), >= 0);
                    break;
                case g_ps_lens_flare_0xE5427265.get_hash():
                    ensure(((ID3D11PixelShader*)pipeline.handle)->SetPrivateData(g_ps_lens_flare_0xE5427265.get_guid(), sizeof(g_ps_lens_flare_0xE5427265.get_hash()), &g_ps_lens_flare_0xE5427265.get_hash()), >= 0);
                    break;
                case g_ps_bloom_prefilter_dof_0xC39285AF.get_hash():
                    ensure(((ID3D11PixelShader*)pipeline.handle)->SetPrivateData(g_ps_bloom_prefilter_dof_0xC39285AF.get_guid(), sizeof(g_ps_bloom_prefilter_dof_0xC39285AF.get_hash()), &g_ps_bloom_prefilter_dof_0xC39285AF.get_hash()), >= 0);
                    break;
                case g_ps_bloom_prefilter_dof_0x6F4F1E8F.get_hash():
                    ensure(((ID3D11PixelShader*)pipeline.handle)->SetPrivateData(g_ps_bloom_prefilter_dof_0x6F4F1E8F.get_guid(), sizeof(g_ps_bloom_prefilter_dof_0x6F4F1E8F.get_hash()), &g_ps_bloom_prefilter_dof_0x6F4F1E8F.get_hash()), >= 0);
                    break;
                case g_ps_bloom_prefilter_dof_0x9113DE68.get_hash():
                    ensure(((ID3D11PixelShader*)pipeline.handle)->SetPrivateData(g_ps_bloom_prefilter_dof_0x9113DE68.get_guid(), sizeof(g_ps_bloom_prefilter_dof_0x9113DE68.get_hash()), &g_ps_bloom_prefilter_dof_0x9113DE68.get_hash()), >= 0);
                    break;
                case g_ps_bloom_prefilter_dof_0xAD03A911.get_hash():
                    ensure(((ID3D11PixelShader*)pipeline.handle)->SetPrivateData(g_ps_bloom_prefilter_dof_0xAD03A911.get_guid(), sizeof(g_ps_bloom_prefilter_dof_0xAD03A911.get_hash()), &g_ps_bloom_prefilter_dof_0xAD03A911.get_hash()), >= 0);
                    break;
                case g_ps_starburst_0xB406D607.get_hash():
                    ensure(((ID3D11PixelShader*)pipeline.handle)->SetPrivateData(g_ps_starburst_0xB406D607.get_guid(), sizeof(g_ps_starburst_0xB406D607.get_hash()), &g_ps_starburst_0xB406D607.get_hash()), >= 0);
                    break;
                case g_ps_starburst_and_lens_dirt_0x2AD953ED.get_hash():
                    ensure(((ID3D11PixelShader*)pipeline.handle)->SetPrivateData(g_ps_starburst_and_lens_dirt_0x2AD953ED.get_guid(), sizeof(g_ps_starburst_and_lens_dirt_0x2AD953ED.get_hash()), &g_ps_starburst_and_lens_dirt_0x2AD953ED.get_hash()), >= 0);
                    break;
                case g_ps_fake_bloom_0x5E0A44B4.get_hash():
                    ensure(((ID3D11PixelShader*)pipeline.handle)->SetPrivateData(g_ps_fake_bloom_0x5E0A44B4.get_guid(), sizeof(g_ps_fake_bloom_0x5E0A44B4.get_hash()), &g_ps_fake_bloom_0x5E0A44B4.get_hash()), >= 0);
                    break;
                case g_ps_fake_bloom_0xFB0EE802.get_hash():
                    ensure(((ID3D11PixelShader*)pipeline.handle)->SetPrivateData(g_ps_fake_bloom_0xFB0EE802.get_guid(), sizeof(g_ps_fake_bloom_0xFB0EE802.get_hash()), &g_ps_fake_bloom_0xFB0EE802.get_hash()), >= 0);
                    break;
                case g_ps_downsample_0xD0DC2E58.get_hash():
                    ensure(((ID3D11PixelShader*)pipeline.handle)->SetPrivateData(g_ps_downsample_0xD0DC2E58.get_guid(), sizeof(g_ps_downsample_0xD0DC2E58.get_hash()), &g_ps_downsample_0xD0DC2E58.get_hash()), >= 0);
                    break;
            }
        }
        if (subobjects[i].type == reshade::api::pipeline_subobject_type::compute_shader) {
            auto desc = (reshade::api::shader_desc*)subobjects[i].data;
            const auto hash = compute_crc32((const uint8_t*)desc->code, desc->code_size);
            switch (hash) {
                case g_cs_ao_main_high_0x1E7B9941.get_hash():
                    ensure(((ID3D11ComputeShader*)pipeline.handle)->SetPrivateData(g_cs_ao_main_high_0x1E7B9941.get_guid(), sizeof(g_cs_ao_main_high_0x1E7B9941.get_hash()), &g_cs_ao_main_high_0x1E7B9941.get_hash()), >= 0);
                    break;
                case g_cs_ao_main_ultra_0x348372D0.get_hash():
                    ensure(((ID3D11ComputeShader*)pipeline.handle)->SetPrivateData(g_cs_ao_main_ultra_0x348372D0.get_guid(), sizeof(g_cs_ao_main_ultra_0x348372D0.get_hash()), &g_cs_ao_main_ultra_0x348372D0.get_hash()), >= 0);
                    break;
                case g_cs_ao_denoise1_0xF6ED18D8.get_hash():
                    ensure(((ID3D11ComputeShader*)pipeline.handle)->SetPrivateData(g_cs_ao_denoise1_0xF6ED18D8.get_guid(), sizeof(g_cs_ao_denoise1_0xF6ED18D8.get_hash()), &g_cs_ao_denoise1_0xF6ED18D8.get_hash()), >= 0);
                    break;
                case g_cs_ao_denoise2_0xBA9A4DB1.get_hash():
                    ensure(((ID3D11ComputeShader*)pipeline.handle)->SetPrivateData(g_cs_ao_denoise2_0xBA9A4DB1.get_guid(), sizeof(g_cs_ao_denoise2_0xBA9A4DB1.get_hash()), &g_cs_ao_denoise2_0xBA9A4DB1.get_hash()), >= 0);
                    break;
            }
        }
    }
}

static bool on_create_resource_view(reshade::api::device* device, reshade::api::resource resource, reshade::api::resource_usage usage_type, reshade::api::resource_view_desc& desc)
{
    auto resource_desc = device->get_resource_desc(resource);

    // Try to filter only render targets that we have upgraded.
    if ((resource_desc.usage & reshade::api::resource_usage::render_target) != 0 || (resource_desc.usage & reshade::api::resource_usage::unordered_access) != 0) {
        // Back buffer.
        if (resource_desc.texture.format == reshade::api::format::r10g10b10a2_unorm) {
            desc.format = reshade::api::format::r10g10b10a2_unorm;
            return true;
        }

        if (resource_desc.texture.format == reshade::api::format::r16g16b16a16_unorm) {
            desc.format = reshade::api::format::r16g16b16a16_unorm;
            return true;
        }
        if (resource_desc.texture.format == reshade::api::format::r16g16b16a16_float) {
            desc.format = reshade::api::format::r16g16b16a16_float;
            return true;
        }
    }

    return false;
}

static bool on_create_resource(reshade::api::device* device, reshade::api::resource_desc& desc, reshade::api::subresource_data* initial_data, reshade::api::resource_usage initial_state)
{
    // Filter RTs and UAVs.
    // Upgradeing textures of size 128x96 crashes the game.
    bool is_size = desc.texture.width == 128u && desc.texture.height == 96u;
    if (((desc.usage & reshade::api::resource_usage::render_target) != 0u || (desc.usage & reshade::api::resource_usage::unordered_access) != 0u) && !is_size) {
        if (desc.texture.format == reshade::api::format::r11g11b10_float) {
            desc.texture.format = reshade::api::format::r16g16b16a16_float;
            return true;
        }
        if (desc.texture.format == reshade::api::format::r8g8b8a8_unorm) {
            desc.texture.format = reshade::api::format::r16g16b16a16_unorm;
            return true;
        }
    }

    return false;
}

// Prevent entering fullscreen mode.
static bool on_set_fullscreen_state(reshade::api::swapchain* swapchain, bool fullscreen, void* hmonitor)
{
    if (g_force_modern_windowed && fullscreen) {
        return true;
    }
    return false;
}

static bool on_create_swapchain(reshade::api::device_api api, reshade::api::swapchain_desc& desc, void* hwnd)
{
    #if 0
    return false;
    #endif

    desc.back_buffer.texture.format = reshade::api::format::r10g10b10a2_unorm;

    if (g_force_modern_windowed) {
        desc.back_buffer_count = std::max(2u, desc.back_buffer_count);
        desc.present_mode = DXGI_SWAP_EFFECT_FLIP_DISCARD;
        desc.fullscreen_state = false;
    }

    if (g_force_vsync_off) {
        if (g_force_modern_windowed) {
            desc.present_flags |= DXGI_SWAP_CHAIN_FLAG_ALLOW_TEARING;
        }
        desc.fullscreen_refresh_rate = 0.0f;
        desc.sync_interval = 0;
    }

    return true;
}

static void on_init_swapchain(reshade::api::swapchain* swapchain, bool resize)
{
    auto native_swapchain = (IDXGISwapChain*)swapchain->get_native();
    DXGI_SWAP_CHAIN_DESC desc;
    native_swapchain->GetDesc(&desc);

    // Save device.
    g_device = (ID3D11Device*)swapchain->get_device()->get_native();

    // Save swapchain size.
    g_swapchain_width = desc.BufferDesc.Width;
    g_swapchain_height = desc.BufferDesc.Height;

	// Reset resolution dependent resources.
	//

	// GTAO.
    release_com_array(g_uav_xe_gtao_prefilter_depths);
    g_managed_resources.unordered_access_views["xe_gtao_main_pass"_h].reset();
    g_managed_resources.unordered_access_views["xe_gtao_denoise_pass1"_h].reset();

    // SMAA.
    g_smaa_rt_metrics.set(g_swapchain_width, g_swapchain_height);
    g_managed_resources.render_target_views["smaa_srgb_scene"_h].reset();
    g_managed_resources.vertex_shaders["smaa_edge_detection"_h].reset();
    g_managed_resources.pixel_shaders["smaa_edge_detection"_h].reset();
    g_managed_resources.depth_stencil_views["smaa"_h].reset();
    g_managed_resources.render_target_views["smaa_edge_detection"_h].reset();
    g_managed_resources.vertex_shaders["smaa_blending_weight_calculation"_h].reset();
    g_managed_resources.pixel_shaders["smaa_blending_weight_calculation"_h].reset();
    g_managed_resources.render_target_views["smaa_blending_weight_calculation"_h].reset();
    g_managed_resources.vertex_shaders["smaa_neighborhood_blending"_h].reset();
    g_managed_resources.pixel_shaders["smaa_neighborhood_blending"_h].reset();
    g_managed_resources.render_target_views["smaa_neighborhood_blending"_h].reset();

    // Bloom.
    release_com_array(g_rtv_bloom_mips_y);
    release_com_array(g_srv_bloom_mips_y);
    release_com_array(g_rtv_bloom_mips_x);
    release_com_array(g_srv_bloom_mips_x);

	g_managed_resources.render_target_views["tonemap_0x29D570D8"_h].reset();

	//
}

static void on_init_device(reshade::api::device* device)
{
    #if 0
    return;
    #endif

    // Set maximum frame latency to 1.
    auto native_device = (ID3D11Device*)device->get_native();
    Com_ptr<IDXGIDevice1> dxgi_device;
    auto hr = native_device->QueryInterface(dxgi_device.put());
    if (SUCCEEDED(hr)) {
        ensure(dxgi_device->SetMaximumFrameLatency(1), >= 0);
    }
}

static void on_destroy_device(reshade::api::device* device)
{
    if (device->get_native() != (uintptr_t)g_device) {
        return;
    }
    g_cb.reset();
    g_managed_resources.clear();

	release_com_array(g_uav_xe_gtao_prefilter_depths);
	release_com_array(g_rtv_bloom_mips_y);
    release_com_array(g_srv_bloom_mips_y);
    release_com_array(g_rtv_bloom_mips_x);
    release_com_array(g_srv_bloom_mips_x);
}

static void read_config()
{
    if (!reshade::get_config_value(nullptr, NAME, "DisableStarBurst", g_disable_starburst)) {
        reshade::set_config_value(nullptr, NAME, "DisableStarBurst", g_disable_starburst);
    }
    if (!reshade::get_config_value(nullptr, NAME, "DisableFakeBloom", g_disable_fake_bloom)) {
        reshade::set_config_value(nullptr, NAME, "DisableFakeBloom", g_disable_fake_bloom);
    }
    if (!reshade::get_config_value(nullptr, NAME, "DisableLensFlare", g_disable_lens_flare)) {
        reshade::set_config_value(nullptr, NAME, "DisableLensFlare", g_disable_lens_flare);
    }
    if (!reshade::get_config_value(nullptr, NAME, "DisableLensDirt", g_disable_lens_dirt)) {
        reshade::set_config_value(nullptr, NAME, "DisableLensDirt", g_disable_lens_dirt);
    }
    if (!reshade::get_config_value(nullptr, NAME, "XeGTAOQuality", g_xe_gtao_quality)) {
        reshade::set_config_value(nullptr, NAME, "XeGTAOQuality", g_xe_gtao_quality);
    }
    if (!reshade::get_config_value(nullptr, NAME, "BloomIntensity", g_bloom_intensity)) {
        reshade::set_config_value(nullptr, NAME, "BloomIntensity", g_bloom_intensity);
    }
    if (!reshade::get_config_value(nullptr, NAME, "Sharpness", g_amd_ffx_cas_sharpness)) {
        reshade::set_config_value(nullptr, NAME, "Sharpness", g_amd_ffx_cas_sharpness);
    }
    if (!reshade::get_config_value(nullptr, NAME, "GrainAmount", g_amd_ffx_lfga_amount)) {
        reshade::set_config_value(nullptr, NAME, "GrainAmount", g_amd_ffx_lfga_amount);
    }
    if (!reshade::get_config_value(nullptr, NAME, "ForceModernWindowed", g_force_modern_windowed)) {
        reshade::set_config_value(nullptr, NAME, "ForceModernWindowed", g_force_modern_windowed);
    }
    if (!reshade::get_config_value(nullptr, NAME, "ForceVsyncOff", g_force_vsync_off)) {
        reshade::set_config_value(nullptr, NAME, "ForceVsyncOff", g_force_vsync_off);
    }

    if (!reshade::get_config_value(nullptr, NAME, "FPSLimit", g_user_set_fps_limit)) {
        reshade::set_config_value(nullptr, NAME, "FPSLimit", g_user_set_fps_limit);
    }
    g_frame_interval = std::chrono::duration<double>(1.0 / (double)g_user_set_fps_limit);

    if (!reshade::get_config_value(nullptr, NAME, "AccountedError", g_user_set_accounted_error)) {
        reshade::set_config_value(nullptr, NAME, "AccountedError", g_user_set_accounted_error);
    }
    g_accounted_error = std::chrono::duration<double>((double)g_user_set_accounted_error / 1000.0);
}

static void draw_settings_overlay(reshade::api::effect_runtime* runtime)
{
    #if DEV
    if (ImGui::Button("Dev button")) {
    }
    ImGui::Spacing();

    // The game may set this a bit later.
    if (ImGui::Button("Check MaximumFrameLatency")) {
        Com_ptr<IDXGIDevice1> dxgi_device;
        ensure(g_device->QueryInterface(dxgi_device.put()), >= 0);
        UINT max_latency;
        ensure(dxgi_device->GetMaximumFrameLatency(&max_latency), >= 0);
        log_debug("MaximumFrameLatency: {}", max_latency);
    }
    ImGui::Spacing();

    if (ImGui::Checkbox("Original tonemap", &g_original_tonemap)) {
        g_managed_resources.pixel_shaders["tonemap_0x29D570D8"_h].reset();
    }
    ImGui::NewLine();
    #endif

    if (ImGui::Checkbox("Disable fake bloom", &g_disable_fake_bloom)) {
        reshade::set_config_value(nullptr, NAME, "DisableFakeBloom", g_disable_fake_bloom);
    }
    if (ImGui::Checkbox("Disable lens flare", &g_disable_lens_flare)) {
        reshade::set_config_value(nullptr, NAME, "DisableLensFlare", g_disable_lens_flare);
    }
    if (ImGui::Checkbox("Disable lens dirt", &g_disable_lens_dirt)) {
        reshade::set_config_value(nullptr, NAME, "DisableLensDirt", g_disable_lens_flare);
        g_managed_resources.pixel_shaders["starburst_and_lens_dirt_0x2AD953ED"_h].reset();
    }
    if (ImGui::Checkbox("Disable star burst", &g_disable_starburst)) {
        reshade::set_config_value(nullptr, NAME, "DisableStarBurst", g_disable_starburst);
        g_managed_resources.pixel_shaders["starburst_and_lens_dirt_0x2AD953ED"_h].reset();
    }
    ImGui::Spacing();

    static constexpr std::array xe_gtao_quality_items = { "Low", "Medium", "High", "Very High", "Ultra" };
    if (ImGui::Combo("XeGTAO quality", &g_xe_gtao_quality, xe_gtao_quality_items.data(), xe_gtao_quality_items.size())) {
        reshade::set_config_value(nullptr, NAME, "XeGTAOQuality", g_xe_gtao_quality);
        g_managed_resources.compute_shaders["xe_gtao_main_pass"_h].reset();
    }
    ImGui::Spacing();

    if (ImGui::SliderFloat("Bloom intensity", &g_bloom_intensity, 0.0f, 2.0f, "%.3f", ImGuiSliderFlags_AlwaysClamp)) {
        reshade::set_config_value(nullptr, NAME, "BloomIntensity", g_bloom_intensity);
        g_managed_resources.pixel_shaders["tonemap_0x29D570D8"_h].reset();
    }
    ImGui::Spacing();

    if (ImGui::SliderFloat("Sharpness", &g_amd_ffx_cas_sharpness, 0.0f, 1.0f, "%.3f", ImGuiSliderFlags_AlwaysClamp)) {
        reshade::set_config_value(nullptr, NAME, "Sharpness", g_amd_ffx_cas_sharpness);
        g_managed_resources.pixel_shaders["pre_ui"_h].reset();
    }
    ImGui::Spacing();

    if (ImGui::SliderFloat("Grain amount", &g_amd_ffx_lfga_amount, 0.0f, 1.0f, "%.3f", ImGuiSliderFlags_AlwaysClamp)) {
        reshade::set_config_value(nullptr, NAME, "GrainAmount", g_amd_ffx_lfga_amount);
        g_managed_resources.pixel_shaders["pre_ui"_h].reset();
    }
    ImGui::Spacing();

    if (ImGui::Checkbox("Force modern windowed", &g_force_modern_windowed)) {
        reshade::set_config_value(nullptr, NAME, "ForceModernWindowed", g_force_modern_windowed);
    }
    if (ImGui::IsItemHovered()) {
        ImGui::SetItemTooltip("Forces modern borderless or non borderless windowed mod.\nRequires restart.");
    }
    ImGui::Spacing();

    if (ImGui::Checkbox("Force vsync off", &g_force_vsync_off)) {
        reshade::set_config_value(nullptr, NAME, "ForceVsyncOff", g_force_vsync_off);
    }
    if (ImGui::IsItemHovered()) {
        ImGui::SetItemTooltip("Requires restart.");
    }
    ImGui::Spacing();

    ImGui::InputFloat("FPS limit", &g_user_set_fps_limit);
    if (ImGui::IsItemDeactivatedAfterEdit()) {
        g_user_set_fps_limit = std::clamp(g_user_set_fps_limit, 20.0f, FLT_MAX);
        reshade::set_config_value(nullptr, NAME, "FPSLimit", g_user_set_fps_limit);
        g_frame_interval = std::chrono::duration<double>(1.0 / (double)g_user_set_fps_limit);
    }

    ImGui::InputInt("Accounted thread sleep error in ms", &g_user_set_accounted_error, 0, 0);
    if (ImGui::IsItemDeactivatedAfterEdit()) {
        g_user_set_accounted_error = std::clamp(g_user_set_accounted_error, 0, 1000);
        reshade::set_config_value(nullptr, NAME, "AccountedError", g_user_set_accounted_error);
        g_accounted_error = std::chrono::duration<double>((double)g_user_set_accounted_error / 1000.0);
    }
}

BOOL APIENTRY DllMain(HMODULE hModule, DWORD fdwReason, LPVOID)
{
    switch (fdwReason) {
        case DLL_PROCESS_ATTACH:
            if (!reshade::register_addon(hModule)) {
                return FALSE;
            }

            //MessageBoxW(0, L"Debug", L"Attach debugger.", MB_OK);

            init_graphical_upgrade_path();
            read_config();

            // Bloom.
            g_bloom_nmips = 6;
            g_rtv_bloom_mips_y.resize(g_bloom_nmips);
            g_srv_bloom_mips_y.resize(g_bloom_nmips);
            g_rtv_bloom_mips_x.resize(g_bloom_nmips);
            g_srv_bloom_mips_x.resize(g_bloom_nmips);
            g_bloom_sigmas.resize(g_bloom_nmips);
            assert(g_bloom_nmips == 6);
            g_bloom_sigmas[0] = 1.5f;
            g_bloom_sigmas[1] = 1.5f;
            g_bloom_sigmas[2] = 1.5f;
            g_bloom_sigmas[3] = 2.0f;
            g_bloom_sigmas[4] = 2.0f;
            g_bloom_sigmas[5] = 2.0f;

            reshade::register_event<reshade::addon_event::finish_present>(on_finish_present);
            reshade::register_event<reshade::addon_event::draw>(on_draw);
            reshade::register_event<reshade::addon_event::draw_indexed>(on_draw_indexed);
            reshade::register_event<reshade::addon_event::dispatch>(on_dispatch);
            reshade::register_event<reshade::addon_event::init_pipeline>(on_init_pipeline);
            reshade::register_event<reshade::addon_event::create_resource_view>(on_create_resource_view);
            reshade::register_event<reshade::addon_event::create_resource>(on_create_resource);
            reshade::register_event<reshade::addon_event::set_fullscreen_state>(on_set_fullscreen_state);
            reshade::register_event<reshade::addon_event::create_swapchain>(on_create_swapchain);
            reshade::register_event<reshade::addon_event::init_swapchain>(on_init_swapchain);
            reshade::register_event<reshade::addon_event::init_device>(on_init_device);
            reshade::register_event<reshade::addon_event::destroy_device>(on_destroy_device);
            reshade::register_overlay(nullptr, draw_settings_overlay);
            break;
        case DLL_PROCESS_DETACH:
            reshade::unregister_addon(hModule);
            break;
    }
    return TRUE;
}
