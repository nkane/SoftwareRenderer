/*
 * Program:     Software Renderer
 * File:        win32_main.c
 * Description: Thin Win32 front-end. Owns a window and a framebuffer, calls
 *              the platform-independent core every frame and blits the result
 *              with StretchDIBits. All rendering lives in src/core.
 *
 * Controls:
 *   1 / 2 / 3     lesson: wireframe / flat shading / z-buffer
 *   M             cycle built-in mesh (knot, scene, sphere, torus)
 *   R             toggle random face colours (lessons 2 and 3)
 *   C             toggle back-face culling
 *   Arrow keys    rotate (pauses auto-rotation)
 *   Space         toggle auto-rotation
 *   Esc           quit
 *
 * Usage: srender_win32.exe [model.obj]
 */
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

#include <stdio.h>

#include "../core/draw.h"
#include "../core/image.h"
#include "../core/mesh.h"
#include "../core/render.h"

static const char *g_builtins[] = {"knot", "scene", "sphere", "torus"};
#define BUILTIN_COUNT ((int)(sizeof(g_builtins) / sizeof(g_builtins[0])))

typedef struct
{
    int running;
    Image image;
    ZBuffer zbuffer;
    Mesh mesh;
    char mesh_name[MAX_PATH];
    int builtin_index; /* -1 when a user OBJ is loaded */
    RenderOptions options;
    int auto_rotate;
    BITMAPINFO bitmap_info;
} AppState;

static AppState g_app;

static int resize_buffers(AppState *app, int width, int height)
{
    if (width < 1)
        width = 1;
    if (height < 1)
        height = 1;
    if (app->image.width == width && app->image.height == height)
        return 0;
    image_free(&app->image);
    zbuffer_free(&app->zbuffer);
    if (image_init(&app->image, width, height) || zbuffer_init(&app->zbuffer, width, height))
        return -1;

    BITMAPINFOHEADER *h = &app->bitmap_info.bmiHeader;
    ZeroMemory(h, sizeof(*h));
    h->biSize = sizeof(*h);
    h->biWidth = width;
    h->biHeight = height; /* positive: bottom-up, same row order as Image */
    h->biPlanes = 1;
    h->biBitCount = 32;
    h->biCompression = BI_RGB;
    return 0;
}

static void load_builtin(AppState *app, int index)
{
    Mesh m;
    if (mesh_make_builtin(&m, g_builtins[index]) != 0)
        return;
    mesh_normalize(&m);
    mesh_free(&app->mesh);
    app->mesh = m;
    app->builtin_index = index;
    snprintf(app->mesh_name, sizeof(app->mesh_name), "%s", g_builtins[index]);
}

static void update_title(HWND window, const AppState *app)
{
    static const char *lesson_names[] = {"", "1: wireframe", "2: flat shading", "3: z-buffer"};
    char title[512];
    snprintf(title, sizeof(title), "Software Renderer - lesson %s - %s%s%s  [1/2/3 M R C arrows space]",
             lesson_names[app->options.lesson], app->mesh_name, app->options.random_colors ? " - random colours" : "",
             app->options.backface_culling ? "" : " - no culling");
    SetWindowTextA(window, title);
}

static void present(HDC dc, const AppState *app, int width, int height)
{
    StretchDIBits(dc, 0, 0, width, height, 0, 0, app->image.width, app->image.height, app->image.pixels,
                  &app->bitmap_info, DIB_RGB_COLORS, SRCCOPY);
}

static LRESULT CALLBACK window_proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    AppState *app = &g_app;
    switch (message)
    {
    case WM_CLOSE:
    case WM_DESTROY:
        app->running = 0;
        return 0;

    case WM_SIZE:
        resize_buffers(app, LOWORD(lparam), HIWORD(lparam));
        return 0;

    case WM_KEYDOWN:
        switch (wparam)
        {
        case '1': app->options.lesson = SR_LESSON_WIREFRAME; break;
        case '2': app->options.lesson = SR_LESSON_FLAT; break;
        case '3': app->options.lesson = SR_LESSON_ZBUFFER; break;
        case 'M': load_builtin(app, (app->builtin_index + 1) % BUILTIN_COUNT); break;
        case 'R': app->options.random_colors = !app->options.random_colors; break;
        case 'C': app->options.backface_culling = !app->options.backface_culling; break;
        case VK_SPACE: app->auto_rotate = !app->auto_rotate; break;
        case VK_LEFT: app->options.yaw -= 0.1f; app->auto_rotate = 0; break;
        case VK_RIGHT: app->options.yaw += 0.1f; app->auto_rotate = 0; break;
        case VK_UP: app->options.pitch -= 0.1f; app->auto_rotate = 0; break;
        case VK_DOWN: app->options.pitch += 0.1f; app->auto_rotate = 0; break;
        case VK_ESCAPE: app->running = 0; break;
        default: break;
        }
        update_title(window, app);
        return 0;

    case WM_PAINT:
    {
        PAINTSTRUCT ps;
        HDC dc = BeginPaint(window, &ps);
        RECT rc;
        GetClientRect(window, &rc);
        if (app->image.pixels)
            present(dc, app, rc.right - rc.left, rc.bottom - rc.top);
        EndPaint(window, &ps);
        return 0;
    }

    default:
        return DefWindowProcA(window, message, wparam, lparam);
    }
}

int WINAPI WinMain(HINSTANCE instance, HINSTANCE prev_instance, LPSTR command_line, int show_command)
{
    (void)prev_instance;
    (void)show_command;
    AppState *app = &g_app;
    render_default_options(&app->options);
    app->auto_rotate = 1;
    app->builtin_index = 0;

    if (command_line && command_line[0])
    {
        char path[MAX_PATH];
        snprintf(path, sizeof(path), "%s", command_line);
        /* strip surrounding quotes added by the shell for paths with spaces */
        size_t len = strlen(path);
        char *p = path;
        if (len >= 2 && path[0] == '"' && path[len - 1] == '"')
        {
            path[len - 1] = '\0';
            p = path + 1;
        }
        char err[256];
        if (mesh_load_obj(&app->mesh, p, err, (int)sizeof(err)) == 0)
        {
            mesh_normalize(&app->mesh);
            app->builtin_index = -1;
            snprintf(app->mesh_name, sizeof(app->mesh_name), "%s", p);
        }
        else
        {
            MessageBoxA(NULL, err, "Software Renderer: cannot load model", MB_ICONWARNING);
        }
    }
    if (app->builtin_index >= 0)
        load_builtin(app, 0);

    WNDCLASSA wc;
    ZeroMemory(&wc, sizeof(wc));
    wc.style = CS_HREDRAW | CS_VREDRAW | CS_OWNDC;
    wc.lpfnWndProc = window_proc;
    wc.hInstance = instance;
    wc.hCursor = LoadCursor(NULL, IDC_ARROW);
    wc.lpszClassName = "SoftwareRendererWindowClass";
    if (!RegisterClassA(&wc))
        return 1;

    HWND window = CreateWindowExA(0, wc.lpszClassName, "Software Renderer", WS_OVERLAPPEDWINDOW | WS_VISIBLE,
                                  CW_USEDEFAULT, CW_USEDEFAULT, 800, 800, 0, 0, instance, 0);
    if (!window)
        return 1;
    RECT rc;
    GetClientRect(window, &rc);
    if (resize_buffers(app, rc.right - rc.left, rc.bottom - rc.top))
        return 1;
    update_title(window, app);

    LARGE_INTEGER freq, last, now;
    QueryPerformanceFrequency(&freq);
    QueryPerformanceCounter(&last);
    app->running = 1;
    HDC dc = GetDC(window); /* CS_OWNDC: safe to keep for the window's lifetime */

    while (app->running)
    {
        MSG msg;
        while (PeekMessageA(&msg, 0, 0, 0, PM_REMOVE))
        {
            if (msg.message == WM_QUIT)
                app->running = 0;
            TranslateMessage(&msg);
            DispatchMessageA(&msg);
        }

        QueryPerformanceCounter(&now);
        float dt = (float)(now.QuadPart - last.QuadPart) / (float)freq.QuadPart;
        last = now;
        if (app->auto_rotate)
            app->options.yaw += 0.6f * dt;

        render_mesh(&app->image, &app->zbuffer, &app->mesh, &app->options, NULL);
        GetClientRect(window, &rc);
        present(dc, app, rc.right - rc.left, rc.bottom - rc.top);
        Sleep(1);
    }

    mesh_free(&app->mesh);
    zbuffer_free(&app->zbuffer);
    image_free(&app->image);
    return 0;
}
