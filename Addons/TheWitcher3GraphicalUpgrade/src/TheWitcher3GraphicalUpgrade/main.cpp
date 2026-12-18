#define DEV 0
#define OUTPUT_ASSEMBLY 0
#include "Include/GraphicalUpgrade.h"
#include "Include/GraphicalUpgradeCB.hlsli.h"
#include "SMAA/SMAA.h"

extern "C" __declspec(dllexport) const char* NAME = "TheWitcher3GraphicalUpgrade";
extern "C" __declspec(dllexport) const char* DESCRIPTION = "v1.0.0";
extern "C" __declspec(dllexport) const char* WEBSITE = "https://github.com/garamond13/ReShade-shaders/tree/main/Addons/TheWitcher3GraphicalUpgrade";

// Shader hooks.
//

constexpr Shader_hash g_ps_lens_dirt_0x620431CF = { 0x620431CF, { 0x684fc630, 0xd52c, 0x4065, { 0xb7, 0x19, 0xc8, 0x51, 0xe, 0xa5, 0x52, 0x72 }}};
constexpr Shader_hash g_ps_rain_drops_0x83CCD02D = { 0x83CCD02D, { 0x42d5c275, 0x479f, 0x43b8, { 0x9a, 0xb8, 0x1e, 0xd6, 0xc5, 0xe3, 0x48, 0x10 }}};
constexpr Shader_hash g_ps_lens_flare_0xC706AD2B = { 0xC706AD2B, { 0xd0d6a539, 0xcae2, 0x49d2, { 0x8b, 0x0, 0x39, 0xe8, 0x9a, 0x7f, 0x75, 0xcc }}};

constexpr Shader_hash g_ps_tonemap_0xB4953357 = { 0xB4953357, { 0x582bd444, 0xe6c7, 0x4cb0, { 0x99, 0x7, 0xb2, 0x5c, 0x4e, 0xba, 0x2e, 0xd8 }}};
constexpr Shader_hash g_ps_tonemap_0xAE7D5FA8 = { 0xAE7D5FA8, { 0x773e35db, 0x704, 0x4f8f, { 0xa7, 0xd3, 0x3e, 0xaa, 0x69, 0x5d, 0x74, 0x25 }}};

constexpr Shader_hash g_ps_lut_0x27EF680B = { 0x27EF680B, { 0xcf5243ac, 0x9e1, 0x468f, { 0xac, 0x27, 0x1d, 0xf2, 0xfc, 0xb8, 0xf3, 0xa1 }}};

constexpr Shader_hash g_ps_pre_ui_0x1E28F70E = { 0x1E28F70E, { 0x3ad00336, 0xfdbe, 0x449d, { 0x9b, 0x42, 0x92, 0xf4, 0xb9, 0x4e, 0xb7, 0x87 }}};
constexpr Shader_hash g_ps_pre_ui_0x9F48B203 = { 0x9F48B203, { 0xc7046e12, 0x78be, 0x469a, { 0x98, 0xb6, 0x99, 0xa2, 0x8e, 0x6d, 0x57, 0x63 }}};
constexpr Shader_hash g_ps_pre_ui_0xA1C06A7D = { 0xA1C06A7D, { 0x97e373, 0x7258, 0x456e, { 0xa9, 0x5d, 0x41, 0x8c, 0xd1, 0x1e, 0x2a, 0x56 }}};
constexpr Shader_hash g_ps_pre_ui_0x649AF4FA = { 0x649AF4FA, { 0x748284ec, 0x5ef9, 0x4a62, { 0x8c, 0xf6, 0xd, 0x72, 0x8b, 0xbf, 0x57, 0x87 }}};
constexpr Shader_hash g_ps_pre_ui_0xC4D2D4F6 = { 0xC4D2D4F6, { 0x45c7fcd6, 0x79ea, 0x4dc9, { 0xb0, 0x81, 0xce, 0x0, 0xde, 0x3d, 0xb7, 0x7f }}};
constexpr Shader_hash g_ps_pre_ui_0x5CBEC131 = { 0x5CBEC131, { 0xc0040a55, 0xd51d, 0x4c68, { 0xaf, 0xb6, 0x8a, 0x23, 0x4a, 0x72, 0x96, 0xa0 }}};

//

static ID3D11Device* g_device;
static Managed_resources g_managed_resources;
static Graphical_upgrade_cb_data g_cb_data;
static Com_ptr<ID3D11Buffer> g_cb;
static int g_swapchain_width;
static int g_swapchain_height;
static bool g_force_vsync_off = true;
static bool g_force_modern_windowed = true;
static bool g_disable_lens_dirt;

// SMAA
static SMAA_rt_metrics g_smaa_rt_metrics;

// FPS limiter.
//

// Exposed to user.
static float g_user_set_fps_limit = 240.0f; // in FPS
static int g_user_set_accounted_error = 2; // in ms

static std::chrono::duration<double> g_frame_interval; // in seconds
static std::chrono::duration<double> g_accounted_error; // in seconds

//

static void post_tonemap(ID3D11DeviceContext* ctx, ID3D11ShaderResourceView* linear_scene, ID3D11ShaderResourceView* srgb_scene, ID3D11RenderTargetView*const* rtv)
{
	#if DEV
	// Primitive topology should be D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST.
	D3D11_PRIMITIVE_TOPOLOGY primitive_topology;
	ctx->IAGetPrimitiveTopology(&primitive_topology);
	if (primitive_topology != D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST) {
		log_debug("Tonemap_0xB4953357: The expected primitive topology wasn't what we expected it to be!");
	}
	#endif

	// Backup
	//

	// Backup VS.
	Com_ptr<ID3D11VertexShader> vs_original;
	ctx->VSGetShader(vs_original.put(), nullptr, nullptr);

	// Backup samplers.
	std::array<ID3D11SamplerState*, 2> ps_samplers_original = {};
	ctx->PSGetSamplers(0, ps_samplers_original.size(), ps_samplers_original.data());

	// Backup OM
	Com_ptr<ID3D11RenderTargetView> rtv_original;
	Com_ptr<ID3D11DepthStencilView> dsv_original;
	ctx->OMGetRenderTargets(1, rtv_original.put(), dsv_original.put());
	Com_ptr<ID3D11DepthStencilState> ds_original;
	UINT stencil_ref_original;
	ctx->OMGetDepthStencilState(ds_original.put(), &stencil_ref_original);

	//
	
	// SMAAEdgeDetection pass
	//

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

	// Create linear sampler.
	[[unlikely]] if (!g_managed_resources.samplers["linear_clamp"_h]) {
		create_sampler_linear_clamp(g_device, g_managed_resources.samplers["linear_clamp"_h].put());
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
	[[unlikely]] if (!g_managed_resources.depth_stencil_views["smaa"_h]) {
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
		ensure(g_device->CreateDepthStencilView(tex.get(), nullptr, g_managed_resources.depth_stencil_views["smaa"_h].put()), >= 0);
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
	ctx->OMSetRenderTargets(1, &g_managed_resources.render_target_views["smaa_edge_detection"_h], g_managed_resources.depth_stencil_views["smaa"_h].get());
	ctx->OMSetDepthStencilState(g_managed_resources.depth_stencils["smaa_disable_depth_replace_stencil"_h].get(), 1);
	ctx->VSSetShader(g_managed_resources.vertex_shaders["smaa_edge_detection"_h].get(), nullptr, 0);
	ctx->PSSetShader(g_managed_resources.pixel_shaders["smaa_edge_detection"_h].get(), nullptr, 0);
	const std::array smaa_edge_detection_smps = { g_managed_resources.samplers["point_clamp"_h].get(), g_managed_resources.samplers["linear_clamp"_h].get() };
	ctx->PSSetSamplers(0, smaa_edge_detection_smps.size(), smaa_edge_detection_smps.data());
	const std::array srvs_smaa_edge_detection = { srgb_scene, g_managed_resources.shader_resource_views["depth"_h].get() };
	ctx->PSSetShaderResources(0, srvs_smaa_edge_detection.size(), srvs_smaa_edge_detection.data());

	ctx->ClearRenderTargetView(g_managed_resources.render_target_views["smaa_edge_detection"_h].get(), g_smaa_clear_color);
	ctx->ClearDepthStencilView(g_managed_resources.depth_stencil_views["smaa"_h].get(), D3D11_CLEAR_STENCIL, 1.0f, 0);
	ctx->Draw(3, 0);

	//

	// SMAABlendingWeightCalculation pass
	//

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
		D3D11_TEXTURE2D_DESC tex_desc = {};
		tex_desc.Width = AREATEX_WIDTH;
		tex_desc.Height = AREATEX_HEIGHT;
		tex_desc.MipLevels = 1;
		tex_desc.ArraySize = 1;
		tex_desc.Format = DXGI_FORMAT_R8G8_UNORM;
		tex_desc.SampleDesc.Count = 1;
		tex_desc.Usage = D3D11_USAGE_IMMUTABLE;
		tex_desc.BindFlags = D3D11_BIND_SHADER_RESOURCE;
		D3D11_SUBRESOURCE_DATA subresource_data = {};
		subresource_data.pSysMem = areaTexBytes;
		subresource_data.SysMemPitch = AREATEX_PITCH;
		Com_ptr<ID3D11Texture2D> tex;
		ensure(g_device->CreateTexture2D(&tex_desc, &subresource_data, tex.put()), >= 0);
		ensure(g_device->CreateShaderResourceView(tex.get(), nullptr, g_managed_resources.shader_resource_views["smaa_area_tex"_h].put()), >= 0);
	}

	// Create search texture.
	[[unlikely]] if (!g_managed_resources.shader_resource_views["smaa_search_tex"_h]) {
		D3D11_TEXTURE2D_DESC tex_desc = {};
		tex_desc.Width = SEARCHTEX_WIDTH;
		tex_desc.Height = SEARCHTEX_HEIGHT;
		tex_desc.MipLevels = 1;
		tex_desc.ArraySize = 1;
		tex_desc.Format = DXGI_FORMAT_R8_UNORM;
		tex_desc.SampleDesc.Count = 1;
		tex_desc.Usage = D3D11_USAGE_IMMUTABLE;
		tex_desc.BindFlags = D3D11_BIND_SHADER_RESOURCE;
		D3D11_SUBRESOURCE_DATA subresource_data = {};
		subresource_data.pSysMem = searchTexBytes;
		subresource_data.SysMemPitch = SEARCHTEX_PITCH;
		Com_ptr<ID3D11Texture2D> tex;
		ensure(g_device->CreateTexture2D(&tex_desc, &subresource_data, tex.put()), >= 0);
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
	ctx->OMSetRenderTargets(1, &g_managed_resources.render_target_views["smaa_blending_weight_calculation"_h], g_managed_resources.depth_stencil_views["smaa"_h].get());
	ctx->OMSetDepthStencilState(g_managed_resources.depth_stencils["smaa_disable_depth_use_stencil"_h].get(), 1);
	ctx->VSSetShader(g_managed_resources.vertex_shaders["smaa_blending_weight_calculation"_h].get(), nullptr, 0);
	ctx->PSSetShader(g_managed_resources.pixel_shaders["smaa_blending_weight_calculation"_h].get(), nullptr, 0);
	const std::array srvs_smaa_blending_weight_calculation = { g_managed_resources.shader_resource_views["smaa_edge_detection"_h].get(), g_managed_resources.shader_resource_views["smaa_area_tex"_h].get(), g_managed_resources.shader_resource_views["smaa_search_tex"_h].get() };
	ctx->PSSetShaderResources(0, srvs_smaa_blending_weight_calculation.size(), srvs_smaa_blending_weight_calculation.data());

	ctx->ClearRenderTargetView(g_managed_resources.render_target_views["smaa_blending_weight_calculation"_h].get(), g_smaa_clear_color);
	ctx->Draw(3, 0);

	//

	// SMAANeighborhoodBlending pass
	//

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
	ctx->OMSetRenderTargets(1, rtv, nullptr);
	ctx->VSSetShader(g_managed_resources.vertex_shaders["smaa_neighborhood_blending"_h].get(), nullptr, 0);
	ctx->PSSetShader(g_managed_resources.pixel_shaders["smaa_neighborhood_blending"_h].get(), nullptr, 0);
	const std::array srvs_neighborhood_blending = { linear_scene, g_managed_resources.shader_resource_views["smaa_blending_weight_calculation"_h].get() };
		ctx->PSSetShaderResources(0, srvs_neighborhood_blending.size(), srvs_neighborhood_blending.data());

	ctx->Draw(3, 0);

	//

	// Restore.
	ctx->VSSetShader(vs_original.get(), nullptr, 0);
	ctx->PSSetSamplers(0, ps_samplers_original.size(), ps_samplers_original.data());
	ctx->OMSetDepthStencilState(ds_original.get(), stencil_ref_original);
}

static void pre_ui(ID3D11DeviceContext* ctx)
{
	// Create constant buffer.
	[[unlikely]] if (!g_cb) {
		create_constant_buffer(g_device, sizeof(g_cb_data), g_cb.put());
	}

	// Update the constant buffer.
	// We need to limit the temporal grain update rate, otherwise grain will flicker.
	constexpr double update_rate = 64.0;
	constexpr uint32_t pattern_lenght = 4096;
	constexpr auto interval = std::chrono::duration_cast<std::chrono::high_resolution_clock::duration>(std::chrono::duration<double>(1.0 / update_rate));
	static auto last_update = std::chrono::high_resolution_clock::now();
	const auto now = std::chrono::high_resolution_clock::now();
	if (now - last_update >= interval) {
		++g_cb_data.noise_index;
		if (g_cb_data.noise_index >= pattern_lenght) {
			g_cb_data.noise_index = 0u;
		}
		update_constant_buffer(ctx, g_cb.get(), &g_cb_data, sizeof(g_cb_data));
		last_update += interval;
	}

	// Bindings.
	ctx->PSSetConstantBuffers(GRAPHICAL_UPGRADE_CB_SLOT, 1, &g_cb);
}

static void on_present(reshade::api::command_queue* queue, reshade::api::swapchain* swapchain, const reshade::api::rect* source_rect, const reshade::api::rect* dest_rect, uint32_t dirty_rect_count, const reshade::api::rect* dirty_rects)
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
	hr = ps->GetPrivateData(g_ps_tonemap_0xB4953357.guid, &size, &hash);
	if (SUCCEEDED(hr) && hash == g_ps_tonemap_0xB4953357.hash) {
		Com_ptr<ID3D11RenderTargetView> rtv;
		ctx->OMGetRenderTargets(1, rtv.put(), nullptr);

		// Tonemap_0xB4953357 pass
		//

		// Create PS.
		[[unlikely]] if (!g_managed_resources.pixel_shaders["tonemap_0xB4953357"_h]) {
			create_pixel_shader(g_device, g_managed_resources.pixel_shaders["tonemap_0xB4953357"_h].put(), L"Tonemap_0xB4953357_ps.hlsl");
		}

		// Create RT and views.
		[[unlikely]] if (!g_managed_resources.render_target_views["tonemap_linear"_h]) {
			// Get RT desc.
			Com_ptr<ID3D11Resource> resource;
			rtv->GetResource(resource.put());
			Com_ptr<ID3D11Texture2D> tex;
			ensure(resource->QueryInterface(tex.put()), >= 0);
			D3D11_TEXTURE2D_DESC tex_desc;
			tex->GetDesc(&tex_desc);

			// Linear.
			ensure(g_device->CreateTexture2D(&tex_desc, nullptr, tex.put()), >= 0);
			ensure(g_device->CreateRenderTargetView(tex.get(), nullptr, g_managed_resources.render_target_views["tonemap_linear"_h].put()), >= 0);
			ensure(g_device->CreateShaderResourceView(tex.get(), nullptr, g_managed_resources.shader_resource_views["tonemap_linear"_h].put()), >= 0);

			// sRGB.
			ensure(g_device->CreateTexture2D(&tex_desc, nullptr, tex.put()), >= 0);
			ensure(g_device->CreateRenderTargetView(tex.get(), nullptr, g_managed_resources.render_target_views["tonemap_srgb"_h].put()), >= 0);
			ensure(g_device->CreateShaderResourceView(tex.get(), nullptr, g_managed_resources.shader_resource_views["tonemap_srgb"_h].put()), >= 0);
		}

		// Bindings.
		const std::array tonemap_0xB4953357_rtvs = { g_managed_resources.render_target_views["tonemap_linear"_h].get(), g_managed_resources.render_target_views["tonemap_srgb"_h].get() };
		ctx->OMSetRenderTargets(tonemap_0xB4953357_rtvs.size(), tonemap_0xB4953357_rtvs.data(), nullptr);
		ctx->PSSetShader(g_managed_resources.pixel_shaders["tonemap_0xB4953357"_h].get(), nullptr, 0);

		cmd_list->draw(vertex_count, instance_count, first_vertex, first_instance);

		//

		post_tonemap(ctx, g_managed_resources.shader_resource_views["tonemap_linear"_h].get(), g_managed_resources.shader_resource_views["tonemap_srgb"_h].get(), &rtv);

		return true;
	}

	size = sizeof(hash);
	hr = ps->GetPrivateData(g_ps_tonemap_0xAE7D5FA8.guid, &size, &hash);
	if (SUCCEEDED(hr) && hash == g_ps_tonemap_0xAE7D5FA8.hash) {
		Com_ptr<ID3D11RenderTargetView> rtv;
		ctx->OMGetRenderTargets(1, rtv.put(), nullptr);

		// Tonemap_0xAE7D5FA8 pass
		//

		// Create PS.
		[[unlikely]] if (!g_managed_resources.pixel_shaders["tonemap_0xAE7D5FA8"_h]) {
			create_pixel_shader(g_device, g_managed_resources.pixel_shaders["tonemap_0xAE7D5FA8"_h].put(), L"Tonemap_0xAE7D5FA8_ps.hlsl");
		}

		// Create RT and views.
		[[unlikely]] if (!g_managed_resources.render_target_views["tonemap_linear"_h]) {
			// Get RT desc.
			Com_ptr<ID3D11RenderTargetView> rtv;
			ctx->OMGetRenderTargets(1, rtv.put(), nullptr);
			Com_ptr<ID3D11Resource> resource;
			rtv->GetResource(resource.put());
			Com_ptr<ID3D11Texture2D> tex;
			ensure(resource->QueryInterface(tex.put()), >= 0);
			D3D11_TEXTURE2D_DESC tex_desc;
			tex->GetDesc(&tex_desc);

			// Linear.
			ensure(g_device->CreateTexture2D(&tex_desc, nullptr, tex.put()), >= 0);
			ensure(g_device->CreateRenderTargetView(tex.get(), nullptr, g_managed_resources.render_target_views["tonemap_linear"_h].put()), >= 0);
			ensure(g_device->CreateShaderResourceView(tex.get(), nullptr, g_managed_resources.shader_resource_views["tonemap_linear"_h].put()), >= 0);

			// sRGB.
			ensure(g_device->CreateTexture2D(&tex_desc, nullptr, tex.put()), >= 0);
			ensure(g_device->CreateRenderTargetView(tex.get(), nullptr, g_managed_resources.render_target_views["tonemap_srgb"_h].put()), >= 0);
			ensure(g_device->CreateShaderResourceView(tex.get(), nullptr, g_managed_resources.shader_resource_views["tonemap_srgb"_h].put()), >= 0);
		}

		// Bindings.
		const std::array tonemap_0xAE7D5FA8_rtvs = { g_managed_resources.render_target_views["tonemap_linear"_h].get(), g_managed_resources.render_target_views["tonemap_srgb"_h].get() };
		ctx->OMSetRenderTargets(tonemap_0xAE7D5FA8_rtvs.size(), tonemap_0xAE7D5FA8_rtvs.data(), nullptr);
		ctx->PSSetShader(g_managed_resources.pixel_shaders["tonemap_0xAE7D5FA8"_h].get(), nullptr, 0);

		cmd_list->draw(vertex_count, instance_count, first_vertex, first_instance);

		//

		post_tonemap(ctx, g_managed_resources.shader_resource_views["tonemap_linear"_h].get(), g_managed_resources.shader_resource_views["tonemap_srgb"_h].get(), &rtv);

		return true;
	}

	size = sizeof(hash);
	hr = ps->GetPrivateData(g_ps_lens_dirt_0x620431CF.guid, &size, &hash);
	if (SUCCEEDED(hr) && hash == g_ps_lens_dirt_0x620431CF.hash) {
		// Create PS.
		[[unlikely]] if (!g_managed_resources.pixel_shaders["lens_dirt_0x620431CF"_h]) {
			const std::string disable_lens_dirt_str = std::to_string((int)g_disable_lens_dirt);
			const D3D_SHADER_MACRO defines[] = {
				{ "DISABLE_LENS_DIRT", disable_lens_dirt_str.c_str() },
				{ nullptr, nullptr }
			};
			create_pixel_shader(g_device, g_managed_resources.pixel_shaders["lens_dirt_0x620431CF"_h].put(), L"LensDirt_0x620431CF_ps.hlsl", "main", defines);
		}

		// Bindings.
		ctx->PSSetShader(g_managed_resources.pixel_shaders["lens_dirt_0x620431CF"_h].get(), nullptr, 0);

		return false;
	}

	size = sizeof(hash);
	hr = ps->GetPrivateData(g_ps_lut_0x27EF680B.guid, &size, &hash);
	if (SUCCEEDED(hr) && hash == g_ps_lut_0x27EF680B.hash) {
		// Create PS.
		[[unlikely]] if (!g_managed_resources.pixel_shaders["lut_0x27EF680B"_h]) {
			create_pixel_shader(g_device, g_managed_resources.pixel_shaders["lut_0x27EF680B"_h].put(), L"LUT_0x27EF680B_ps.hlsl");
		}

		// Bindings.
		ctx->PSSetShader(g_managed_resources.pixel_shaders["lut_0x27EF680B"_h].get(), nullptr, 0);

		return false;
	}

	size = sizeof(hash);
	hr = ps->GetPrivateData(g_ps_pre_ui_0x9F48B203.guid, &size, &hash);
	if (SUCCEEDED(hr) && hash == g_ps_pre_ui_0x9F48B203.hash) {
		pre_ui(ctx);

		// Create PS.
		[[unlikely]] if (!g_managed_resources.pixel_shaders["pre_ui_0x9F48B203"_h]) {
			create_pixel_shader(g_device, g_managed_resources.pixel_shaders["pre_ui_0x9F48B203"_h].put(), L"PreUI_0x9F48B203_ps.hlsl");
		}

		// Bindings.
		ctx->PSSetShader(g_managed_resources.pixel_shaders["pre_ui_0x9F48B203"_h].get(), nullptr, 0);

		return false;
	}

	size = sizeof(hash);
	hr = ps->GetPrivateData(g_ps_pre_ui_0xA1C06A7D.guid, &size, &hash);
	if (SUCCEEDED(hr) && hash == g_ps_pre_ui_0xA1C06A7D.hash) {
		pre_ui(ctx);

		// Create PS.
		[[unlikely]] if (!g_managed_resources.pixel_shaders["pre_ui_0xA1C06A7D"_h]) {
			create_pixel_shader(g_device, g_managed_resources.pixel_shaders["pre_ui_0xA1C06A7D"_h].put(), L"PreUI_0xA1C06A7D_ps.hlsl");
		}

		// Bindings.
		ctx->PSSetShader(g_managed_resources.pixel_shaders["pre_ui_0xA1C06A7D"_h].get(), nullptr, 0);

		return false;
	}

	size = sizeof(hash);
	hr = ps->GetPrivateData(g_ps_pre_ui_0x1E28F70E.guid, &size, &hash);
	if (SUCCEEDED(hr) && hash == g_ps_pre_ui_0x1E28F70E.hash) {
		pre_ui(ctx);

		// Create PS.
		[[unlikely]] if (!g_managed_resources.pixel_shaders["pre_ui_0x1E28F70E"_h]) {
			create_pixel_shader(g_device, g_managed_resources.pixel_shaders["pre_ui_0x1E28F70E"_h].put(), L"PreUI_0x1E28F70E_ps.hlsl");
		}

		// Bindings.
		ctx->PSSetShader(g_managed_resources.pixel_shaders["pre_ui_0x1E28F70E"_h].get(), nullptr, 0);

		return false;
	}

	size = sizeof(hash);
	hr = ps->GetPrivateData(g_ps_pre_ui_0x649AF4FA.guid, &size, &hash);
	if (SUCCEEDED(hr) && hash == g_ps_pre_ui_0x649AF4FA.hash) {
		pre_ui(ctx);

		// Create PS.
		[[unlikely]] if (!g_managed_resources.pixel_shaders["pre_ui_0x649AF4FA"_h]) {
			create_pixel_shader(g_device, g_managed_resources.pixel_shaders["pre_ui_0x649AF4FA"_h].put(), L"PreUI_0x649AF4FA_ps.hlsl");
		}

		// Bindings.
		ctx->PSSetShader(g_managed_resources.pixel_shaders["pre_ui_0x649AF4FA"_h].get(), nullptr, 0);

		return false;
	}

	size = sizeof(hash);
	hr = ps->GetPrivateData(g_ps_pre_ui_0x5CBEC131.guid, &size, &hash);
	if (SUCCEEDED(hr) && hash == g_ps_pre_ui_0x5CBEC131.hash) {
		pre_ui(ctx);

		// Create PS.
		[[unlikely]] if (!g_managed_resources.pixel_shaders["pre_ui_0x5CBEC131"_h]) {
			create_pixel_shader(g_device, g_managed_resources.pixel_shaders["pre_ui_0x5CBEC131"_h].put(), L"PreUI_0x5CBEC131_ps.hlsl");
		}

		// Bindings.
		ctx->PSSetShader(g_managed_resources.pixel_shaders["pre_ui_0x5CBEC131"_h].get(), nullptr, 0);

		return false;
	}

	size = sizeof(hash);
	hr = ps->GetPrivateData(g_ps_pre_ui_0xC4D2D4F6.guid, &size, &hash);
	if (SUCCEEDED(hr) && hash == g_ps_pre_ui_0xC4D2D4F6.hash) {
		pre_ui(ctx);

		// Create PS.
		[[unlikely]] if (!g_managed_resources.pixel_shaders["pre_ui_0xC4D2D4F6"_h]) {
			create_pixel_shader(g_device, g_managed_resources.pixel_shaders["pre_ui_0xC4D2D4F6"_h].put(), L"PreUI_0xC4D2D4F6_ps.hlsl");
		}

		// Bindings.
		ctx->PSSetShader(g_managed_resources.pixel_shaders["pre_ui_0xC4D2D4F6"_h].get(), nullptr, 0);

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
	hr = ps->GetPrivateData(g_ps_rain_drops_0x83CCD02D.guid, &size, &hash);
	if (SUCCEEDED(hr) && hash == g_ps_rain_drops_0x83CCD02D.hash) {
		if (g_disable_lens_dirt) {
			return true;
		}
		return false;
	}

	size = sizeof(hash);
	hr = ps->GetPrivateData(g_ps_lens_flare_0xC706AD2B.guid, &size, &hash);
	if (SUCCEEDED(hr) && hash == g_ps_lens_flare_0xC706AD2B.hash) {
		if (g_disable_lens_dirt) {
			return true;
		}
		return false;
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
				case g_ps_tonemap_0xB4953357.hash:
					ensure(((ID3D11PixelShader*)pipeline.handle)->SetPrivateData(g_ps_tonemap_0xB4953357.guid, sizeof(g_ps_tonemap_0xB4953357.hash), &g_ps_tonemap_0xB4953357.hash), >= 0);
					return;
				case g_ps_tonemap_0xAE7D5FA8.hash:
					ensure(((ID3D11PixelShader*)pipeline.handle)->SetPrivateData(g_ps_tonemap_0xAE7D5FA8.guid, sizeof(g_ps_tonemap_0xAE7D5FA8.hash), &g_ps_tonemap_0xAE7D5FA8.hash), >= 0);
					return;
				case g_ps_lens_dirt_0x620431CF.hash:
					ensure(((ID3D11PixelShader*)pipeline.handle)->SetPrivateData(g_ps_lens_dirt_0x620431CF.guid, sizeof(g_ps_lens_dirt_0x620431CF.hash), &g_ps_lens_dirt_0x620431CF.hash), >= 0);
					return;
				case g_ps_rain_drops_0x83CCD02D.hash:
					ensure(((ID3D11PixelShader*)pipeline.handle)->SetPrivateData(g_ps_rain_drops_0x83CCD02D.guid, sizeof(g_ps_rain_drops_0x83CCD02D.hash), &g_ps_rain_drops_0x83CCD02D.hash), >= 0);
					return;
				case g_ps_lut_0x27EF680B.hash:
					ensure(((ID3D11PixelShader*)pipeline.handle)->SetPrivateData(g_ps_lut_0x27EF680B.guid, sizeof(g_ps_lut_0x27EF680B.hash), &g_ps_lut_0x27EF680B.hash), >= 0);
					return;
				case g_ps_pre_ui_0x9F48B203.hash:
					ensure(((ID3D11PixelShader*)pipeline.handle)->SetPrivateData(g_ps_pre_ui_0x9F48B203.guid, sizeof(g_ps_pre_ui_0x9F48B203.hash), &g_ps_pre_ui_0x9F48B203.hash), >= 0);
					return;
				case g_ps_pre_ui_0xA1C06A7D.hash:
					ensure(((ID3D11PixelShader*)pipeline.handle)->SetPrivateData(g_ps_pre_ui_0xA1C06A7D.guid, sizeof(g_ps_pre_ui_0xA1C06A7D.hash), &g_ps_pre_ui_0xA1C06A7D.hash), >= 0);
					return;
				case g_ps_lens_flare_0xC706AD2B.hash:
					ensure(((ID3D11PixelShader*)pipeline.handle)->SetPrivateData(g_ps_lens_flare_0xC706AD2B.guid, sizeof(g_ps_lens_flare_0xC706AD2B.hash), &g_ps_lens_flare_0xC706AD2B.hash), >= 0);
					return;
				case g_ps_pre_ui_0x1E28F70E.hash:
					ensure(((ID3D11PixelShader*)pipeline.handle)->SetPrivateData(g_ps_pre_ui_0x1E28F70E.guid, sizeof(g_ps_pre_ui_0x1E28F70E.hash), &g_ps_pre_ui_0x1E28F70E.hash), >= 0);
					return;
				case g_ps_pre_ui_0x649AF4FA.hash:
					ensure(((ID3D11PixelShader*)pipeline.handle)->SetPrivateData(g_ps_pre_ui_0x649AF4FA.guid, sizeof(g_ps_pre_ui_0x649AF4FA.hash), &g_ps_pre_ui_0x649AF4FA.hash), >= 0);
					return;
				case g_ps_pre_ui_0x5CBEC131.hash:
					ensure(((ID3D11PixelShader*)pipeline.handle)->SetPrivateData(g_ps_pre_ui_0x5CBEC131.guid, sizeof(g_ps_pre_ui_0x5CBEC131.hash), &g_ps_pre_ui_0x5CBEC131.hash), >= 0);
					return;
				case g_ps_pre_ui_0xC4D2D4F6.hash:
					ensure(((ID3D11PixelShader*)pipeline.handle)->SetPrivateData(g_ps_pre_ui_0xC4D2D4F6.guid, sizeof(g_ps_pre_ui_0xC4D2D4F6.hash), &g_ps_pre_ui_0xC4D2D4F6.hash), >= 0);
					return;
			}
		}
	}
}

static bool on_create_resource_view(reshade::api::device* device, reshade::api::resource resource, reshade::api::resource_usage usage_type, reshade::api::resource_view_desc& desc)
{
	auto resource_desc = device->get_resource_desc(resource);

	// Try to filter only render targets that we have upgraded.
	if ((resource_desc.usage & reshade::api::resource_usage::render_target) != 0 || (resource_desc.usage & reshade::api::resource_usage::unordered_access) != 0) {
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
	if ((desc.usage & reshade::api::resource_usage::render_target) != 0 || (desc.usage & reshade::api::resource_usage::unordered_access) != 0) {
		if (desc.texture.format == reshade::api::format::r11g11b10_float) {
			desc.texture.format = reshade::api::format::r16g16b16a16_float;
			return true;
		}
	}

	return false;
}

static bool on_create_sampler(reshade::api::device* device, reshade::api::sampler_desc& desc)
{
	if (desc.filter == reshade::api::filter_mode::anisotropic) {
		// The game uses max 8x.
		desc.max_anisotropy = 16.0f;
	}
	desc.mip_lod_bias = std::max(0.0f, desc.mip_lod_bias);
	return true;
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

	g_managed_resources.render_target_views["tonemap_linear"_h].reset();
	g_managed_resources.shader_resource_views["tonemap_linear"_h].reset();
	g_managed_resources.render_target_views["tonemap_srgb"_h].reset();
	g_managed_resources.shader_resource_views["tonemap_srgb"_h].reset();

	// SMAA.
	g_smaa_rt_metrics.set(g_swapchain_width, g_swapchain_height);
	g_managed_resources.pixel_shaders["smaa_pre_pass"_h].reset();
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
}

static void read_config()
{
	if (!reshade::get_config_value(nullptr, NAME, "DisableLensDirt", g_disable_lens_dirt)) {
		reshade::set_config_value(nullptr, NAME, "DisableLensDirt", g_disable_lens_dirt);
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
	ImGui::NewLine();
	#endif

	if (ImGui::Checkbox("Disable lens dirt", &g_disable_lens_dirt)) {
		g_managed_resources.pixel_shaders["lens_dirt_0x620431CF"_h].reset();
		reshade::set_config_value(nullptr, NAME, "DisableLensDirt", g_disable_lens_dirt);
	}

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
			reshade::register_event<reshade::addon_event::present>(on_present);
			reshade::register_event<reshade::addon_event::draw>(on_draw);
			reshade::register_event<reshade::addon_event::draw_indexed>(on_draw_indexed);
			reshade::register_event<reshade::addon_event::init_pipeline>(on_init_pipeline);
			reshade::register_event<reshade::addon_event::create_resource_view>(on_create_resource_view);
			reshade::register_event<reshade::addon_event::create_resource>(on_create_resource);
			reshade::register_event<reshade::addon_event::create_sampler>(on_create_sampler);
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
