#define WLR_USE_UNSTABLE

#include <hyprland/src/render/Renderer.hpp>
#include <hyprland/src/render/OpenGL.hpp>

#include "globals.hpp"

using namespace Render::GL;

// Methods
inline CFunctionHook* g_pRenderRectHook = nullptr;
typedef void (*origRenderRect)(CHyprOpenGLImpl*, const CBox&, const CHyprColor&, CHyprOpenGLImpl::SRectRenderData);

void hkRenderRect(CHyprOpenGLImpl* thisptr, const CBox& box, const CHyprColor& col, CHyprOpenGLImpl::SRectRenderData data) {
    if (!data.blur) {
        (*(origRenderRect)g_pRenderRectHook->m_original)(thisptr, box, col, data);
        return;
    }

    if (!data.damage)
        data.damage = &g_pHyprRenderer->m_renderData.damage;

    if (data.damage->empty())
        return;

    CRegion damage{g_pHyprRenderer->m_renderData.damage};
    damage.intersect(box);

    auto blurredBG = data.xray ? g_pHyprRenderer->m_renderData.pMonitor->resources()->m_blurFB->getTexture() : g_pHyprRenderer->blurMainFramebuffer(data.blurA, &damage);

    g_pHyprRenderer->pushMonitorTransformEnabled(true);
    const auto SAVEDRENDERMODIF               = g_pHyprRenderer->m_renderData.renderModif;
    g_pHyprRenderer->m_renderData.renderModif = {}; // fix shit

    auto& m_renderData = g_pHyprRenderer->m_renderData;

    CBox  transformedBox = box;
    transformedBox.transform(Math::wlTransformToHyprutils(Math::invertTransform(m_renderData.pMonitor->m_transform)), m_renderData.pMonitor->m_transformedSize.x,
                             m_renderData.pMonitor->m_transformedSize.y);

    CBox monitorSpaceBox = {transformedBox.pos().x / m_renderData.pMonitor->m_pixelSize.x * m_renderData.pMonitor->m_transformedSize.x,
                            transformedBox.pos().y / m_renderData.pMonitor->m_pixelSize.y * m_renderData.pMonitor->m_transformedSize.y,
                            transformedBox.width / m_renderData.pMonitor->m_pixelSize.x * m_renderData.pMonitor->m_transformedSize.x,
                            transformedBox.height / m_renderData.pMonitor->m_pixelSize.y * m_renderData.pMonitor->m_transformedSize.y};

    auto textureRenderData = CHyprOpenGLImpl::STextureRenderData{
        .damage                      = &damage,
        .a                           = data.blurA,
        .round                       = data.round,
        .roundingPower               = data.roundingPower,
        .allowCustomUV               = true,
        .allowDim                    = false,
        .noAA                        = false,
        .primarySurfaceUVTopLeft     = monitorSpaceBox.pos() / m_renderData.pMonitor->m_transformedSize,
        .primarySurfaceUVBottomRight = (monitorSpaceBox.pos() + monitorSpaceBox.size()) / m_renderData.pMonitor->m_transformedSize,
    };

    thisptr->renderTexture(blurredBG, box, textureRenderData);

    g_pHyprRenderer->popMonitorTransformEnabled();
    g_pHyprRenderer->m_renderData.renderModif = SAVEDRENDERMODIF;

    auto newData = data;
    newData.blur = false;

    (*(origRenderRect)g_pRenderRectHook->m_original)(thisptr, box, col, newData);
}

// Do NOT change this function.
APICALL EXPORT std::string PLUGIN_API_VERSION() {
    return HYPRLAND_API_VERSION;
}

APICALL EXPORT PLUGIN_DESCRIPTION_INFO PLUGIN_INIT(HANDLE handle) {
    PHANDLE = handle;

    const std::string HASH        = __hyprland_api_get_hash();
    const std::string CLIENT_HASH = __hyprland_api_get_client_hash();

    if (HASH != CLIENT_HASH) {
        HyprlandAPI::addNotification(PHANDLE, "[renderrect-blur-fix] Failure in initialization: Version mismatch (headers ver is not equal to running hyprland ver)",
                                     CHyprColor{1.0, 0.2, 0.2, 1.0}, 5000);
        throw std::runtime_error("[renderrect-blur-fix] Version mismatch");
    }

    auto FNS = HyprlandAPI::findFunctionsByName(PHANDLE, "renderRect");
    for (auto& fn : FNS) {
        if (!fn.demangled.contains("CHyprOpenGLImpl"))
            continue;

        g_pRenderRectHook = HyprlandAPI::createFunctionHook(PHANDLE, fn.address, (void*)::hkRenderRect);
        break;
    }

    bool success = g_pRenderRectHook->hook();

    if (!success) {
        HyprlandAPI::addNotification(PHANDLE, "[renderrect-blur-fix] Failure in initialization (hook failed)!", CHyprColor{1.0, 0.2, 0.2, 1.0}, 5000);
        throw std::runtime_error("[renderrect-blur-fix] Hooks failed");
    }

    return {"renderrect-blur-fix", "A plugin to fix renderRect blur rounding", "giacomozama", "1.0"};
}

APICALL EXPORT void PLUGIN_EXIT() {}
