// Build unchanged against the Phase 4 and Phase 5 game objects.
#include "App.h"
#include "rendering/EnemyTankRendererImpl.h"
#include "rendering/RenderContext.h"
#include "gameplay/GameplayDefinitions.h"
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
    EnemyTankRendererImpl renderer(&resources);
    if (!renderer.Initialize()) return 4;
    auto& context = RenderContext::Current();
    context.SetProjection(Matrix4::Perspective(45, 1, .1f, 100));
    context.SetLighting(true);
    const TankType types[] = {TankType::TYPE_GREY, TankType::TYPE_RED,
        TankType::TYPE_BLUE, TankType::TYPE_YELLOW, TankType::TYPE_PURPLE};
    const float yaws[] = {0, 90, 180, 270, 45};
    const float aims[] = {0, 45, 90, 180, 270};
    const auto& definitions = Gameplay::BuiltInDefinitions();
    for (int frame = 0; frame < 12; ++frame)
    {
        context.SetView(frame < 5 ? Matrix4::LookAt(0, 2.4f, 5.2f, 0, .1f, 0, 0, 1, 0) :
            Matrix4::LookAt(1.3f, 1.1f, 1.6f, 0, .1f, 0, 0, 1, 0));
        glViewport(0, 0, 480, 480);
        glDisable(GL_SCISSOR_TEST);
        glDepthMask(GL_TRUE);
        glClearColor(.03f, .04f, .07f, 1);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
        renderer.SetupRenderState();
        for (int secondary = 0; secondary < (frame < 5 ? 5 : 1); ++secondary)
        {
            TankRenderData tank{};
            tank.alive = frame != 10;
            tank.isPlayer = frame == 11;
            tank.health = frame == 9 ? 25 : 100;
            tank.maxHealth = 100;
            if (frame < 5)
            {
                tank.type1 = types[frame];
                tank.type2 = types[secondary];
                const auto& primary = definitions.types.at(tank.type1);
                const auto& body = definitions.types.at(tank.type2);
                tank.primaryColor = Color(primary.r, primary.g, primary.b);
                tank.secondaryColor = Color(body.r, body.g, body.b);
                tank.position.x = (secondary - 2) * .9f;
                tank.bodyRotation.y = yaws[frame];
                tank.turretRotation.y = aims[frame];
            }
            else
            {
                tank.primaryColor = Color(.05f, .15f, .3f);
                tank.secondaryColor = Color(.1f, .25f, .05f);
                if (frame == 6) { tank.bodyRotation.y = 90; tank.turretRotation.y = 90; }
                if (frame == 7) { tank.bodyRotation.y = 25; tank.turretRotation.y = 135; }
                if (frame == 8)
                {
                    tank.bodyRotation = Vector3(20, 45, 15);
                    tank.turretRotation = Vector3(-10, 90, 20);
                }
            }
            renderer.Render(tank);
        }
        renderer.CleanupRenderState();
        glFinish();
        if (glGetError() != GL_NO_ERROR) return 5;
        std::vector<unsigned char> pixels(480 * 480 * 4);
        glReadPixels(0, 0, 480, 480, GL_RGBA, GL_UNSIGNED_BYTE, pixels.data());
        if (glGetError() != GL_NO_ERROR) return 6;
        std::ofstream out(prefix + "-" + std::to_string(frame) + ".ppm", std::ios::binary);
        out << "P6\n480 480\n255\n";
        for (int y = 479; y >= 0; --y)
            for (int x = 0; x < 480; ++x)
                out.write(reinterpret_cast<char*>(pixels.data() + (y * 480 + x) * 4), 3);
        if (!out) return 7;
    }
    renderer.Cleanup();
    resources.Cleanup();
    graphics.resourceManager.reset();
    video.Stop();
#ifdef __EMSCRIPTEN__
    EM_ASM({ Module.fixtureReady = true; });
#endif
}
