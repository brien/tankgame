// Deterministic production-renderer comparisons, native and WebGL.
#include "App.h"
#include "rendering/PlayerTankRenderer.h"
#include "rendering/ItemRenderer.h"
#include "rendering/RenderContext.h"
#ifdef GLB_MIGRATION_LEGACY_REFERENCE
#include "igtl_qmesh.h"
#endif
#include <fstream>
#include <vector>
#ifdef __EMSCRIPTEN__
#include <emscripten.h>
#endif

int main(int argc, char** argv)
{
#ifdef __EMSCRIPTEN__
    const std::string prefix = "/fixture";
#else
    if (argc != 2) return 1;
    const std::string prefix = argv[1];
#endif
    App app;
    SoundTask sound;
    VideoTask video;
    GraphicsTask graphics;
    app.soundTask = &sound;
    app.graphicsTask = &graphics;
    if (!video.Start()) return 2;
    graphics.resourceManager.reset(new ResourceManager);
    auto& resources = graphics.Resources();
    if (!resources.Initialize()) return 3;
#ifdef GLB_MIGRATION_LEGACY_REFERENCE
    // Test-only reference: replace the three catalogue uploads with exactly the
    // Phase 3 GSM geometry, including the original per-face item extrusion.
    const char* files[] = {"nowbody.gsm", "nowturret.gsm", "body.gsm"};
    const GeometryResource models[] = {GeometryResource::TankBody,
        GeometryResource::TankTurret, GeometryResource::Item};
    for (unsigned i = 0; i < 3; ++i)
    {
        igtl_QGLMesh mesh;
        FILE* file = std::fopen(files[i], "rb");
        if (!file) return 7;
        const bool loaded = mesh.LoadGSM(file);
        std::fclose(file);
        if (!loaded) return 8;
        resources.GetGeometry(models[i]).SetGeometry(i == 2 ?
            mesh.CreateTriangleExtrudedGeometry(.01f) : mesh.CreateTriangleGeometry());
    }
#endif
    auto& context = RenderContext::Current();
    context.SetProjection(Matrix4::Perspective(45, 1, .1f, 100));
    context.SetLighting(true);
    ItemRenderer items;
    items.Initialize();
    for (int frame = 0; frame < 9; ++frame)
    {
        context.SetView(Matrix4::LookAt(1.3f, 1.1f, 1.6f, 0, .1f, 0, 0, 1, 0));
        glViewport(0, 0, 480, 480);
        glDisable(GL_SCISSOR_TEST);
        glDisable(GL_BLEND);
        glEnable(GL_DEPTH_TEST);
        glDepthMask(GL_TRUE);
        glDepthFunc(GL_LESS);
        glEnable(GL_CULL_FACE);
        glCullFace(GL_BACK);
        glFrontFace(GL_CW);
        glClearColor(.03f, .04f, .07f, 1);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
        TankRenderData tank{};
        tank.primaryColor = Color(.2f, .5f, .8f);
        tank.secondaryColor = Color(.3f, .6f, .2f);
        tank.alive = true;
        tank.health = tank.maxHealth = 100;
        tank.charge = 100;
        tank.specialChargeCost = 50;
        tank.bodyRotation.y = 25;
        const float rotations[] = {0, 45, 90, 180};
        tank.turretRotation.y = frame < 4 ? rotations[frame] : 0;
        if (frame == 4)
        {
            context.SetView(Matrix4::LookAt(0, 2.4f, 3.2f, 0, 0, 0, 0, 1, 0));
            const TankType types[] = {TankType::TYPE_RED, TankType::TYPE_BLUE,
                TankType::TYPE_YELLOW, TankType::TYPE_PURPLE, TankType::TYPE_GREY};
            std::vector<ItemRenderData> pickups;
            for (int i = 0; i < 5; ++i)
            {
                ItemRenderData item{};
                item.visible = true;
                item.itemType = types[i];
                item.position = Vector3((i - 2) * .55f, 0, 0);
                item.rotationY = i * 30;
                pickups.push_back(item);
            }
            items.RenderItems(pickups);
        }
        else
        {
            PlayerTankRenderer::RenderPlayerTank(tank, 0);
            if (frame >= 6)
            {
                // Frame 6 preserves production winding/culling. Frames 7/8
                // isolate front-surface overlays, which the legacy CW state
                // otherwise culls, to verify UVs and the charge threshold.
                if (frame >= 7) glDisable(GL_CULL_FACE);
                if (frame == 7) tank.charge = 0;
                PlayerTankRenderer::RenderPlayerEffects(tank, 0);
            }
        }
        glFinish();
        if (glGetError() != GL_NO_ERROR) return 4;
        std::vector<unsigned char> pixels(480 * 480 * 4);
        glReadPixels(0, 0, 480, 480, GL_RGBA, GL_UNSIGNED_BYTE, pixels.data());
        if (glGetError() != GL_NO_ERROR) return 5;
        std::ofstream out(prefix + "-" + std::to_string(frame) + ".ppm", std::ios::binary);
        out << "P6\n480 480\n255\n";
        for (int y = 479; y >= 0; --y)
            for (int x = 0; x < 480; ++x)
                out.write(reinterpret_cast<char*>(pixels.data() + (y * 480 + x) * 4), 3);
        if (!out) return 6;
    }
    items.Cleanup();
    resources.Cleanup();
    graphics.resourceManager.reset();
    video.Stop();
#ifdef __EMSCRIPTEN__
    EM_ASM({ Module.fixtureReady = true; });
#endif
}
