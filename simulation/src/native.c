#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <mujoco/mujoco.h>

typedef struct {
    mjModel *m;
    mjData *d;
    double *cfg;
    int count, entries, blocked, stock;
    double target, arrived;
    HWND window;
    HDC dc;
    HGLRC gl;
    mjvScene scene;
    mjrContext context;
    mjvCamera camera;
    mjvOption options;
} Plant;

void plant_close(Plant *p) {
    if (p->gl) {
        if (wglGetCurrentContext() == p->gl) {
            mjr_freeContext(&p->context);
            mjv_freeScene(&p->scene);
            wglMakeCurrent(NULL, NULL);
        }
        wglDeleteContext(p->gl);
    }
    if (p->dc) ReleaseDC(p->window, p->dc);
    if (p->window) DestroyWindow(p->window);
    if (p->d) mj_deleteData(p->d);
    if (p->m) mj_deleteModel(p->m);
    free(p);
}

void plant_camera(Plant *p, int action, double dx, double dy) {
    if (!action) {
        // Start the free camera on the XML overview axis, looking at the rail.
        const double *pos = p->d->cam_xpos, *mat = p->d->cam_xmat;
        mjv_defaultCamera(&p->camera);
        p->camera.distance = hypot(pos[0], pos[1]) / hypot(mat[2], mat[5]);
        for (int i=0; i<3; i++)
            p->camera.lookat[i] = pos[i] - p->camera.distance * mat[3*i+2];
        p->camera.azimuth = atan2(-mat[5], -mat[2]) * 180 / mjPI;
        p->camera.elevation = -asin(mat[8]) * 180 / mjPI;
        return;
    }
    mjv_moveCamera(p->m, action, dx, dy, &p->camera);
}

static int renderer(Plant *p) {
    // Dedicated hidden WGL context: MuJoCo never changes egui's OpenGL state.
    p->window = CreateWindowA("STATIC", "", WS_POPUP, 0, 0, 1, 1, NULL, NULL, NULL, NULL);
    if (!p->window || !(p->dc = GetDC(p->window))) return 0;
    PIXELFORMATDESCRIPTOR fmt = {.nSize=sizeof(fmt), .nVersion=1,
        .dwFlags=PFD_DRAW_TO_WINDOW | PFD_SUPPORT_OPENGL | PFD_DOUBLEBUFFER,
        .iPixelType=PFD_TYPE_RGBA, .cColorBits=24, .cDepthBits=24};
    int format = ChoosePixelFormat(p->dc, &fmt);
    if (!format || !SetPixelFormat(p->dc, format, &fmt)) return 0;
    p->gl = wglCreateContext(p->dc);
    if (!p->gl || !wglMakeCurrent(p->dc, p->gl)) return 0;
    plant_camera(p, 0, 0, 0);
    mjv_defaultOption(&p->options);
    mjv_defaultScene(&p->scene);
    mjv_makeScene(p->m, &p->scene, 2000);
    mjr_defaultContext(&p->context);
    mjr_makeContext(p->m, &p->context, mjFONTSCALE_100);
    mjr_setBuffer(mjFB_OFFSCREEN, &p->context);
    return p->context.currentBuffer == mjFB_OFFSCREEN && mjr_getError() == 0;
}

Plant *plant_open(const char *path, int render, char *error, int *nq) {
    if (mj_version() != mjVERSION_HEADER) {
        strcpy_s(error, 1024, "MuJoCo header/DLL version mismatch");
        return NULL;
    }
    Plant *p = calloc(1, sizeof(*p));
    if (!p) { strcpy_s(error, 1024, "Allocation failed"); return NULL; }
    mjModel *m = p->m = mj_loadXML(path, NULL, error, 1024);
    if (!m) goto fail;
    strcpy_s(error, 1024, "Expected exported HIL rail model");
    if (m->nkey != 1 || m->nu != 1 || m->ncam < 1 || m->nnumeric != 1 ||
        m->numeric_size[0] != 8 || mj_name2id(m, mjOBJ_JOINT, "servo") != 0) goto fail;
    p->cfg = m->numeric_data;
    p->count = (int)p->cfg[0];
    if (p->count <= 0 || p->count > 100 || m->nq != 1+7*p->count ||
        m->nv != 1+6*p->count || m->nbody != 2+p->count) goto fail;
    for (int i=0; i<p->count; i++) {
        char name[40];
        sprintf_s(name, sizeof(name), "capsule_%d", i);
        if (mj_name2id(m, mjOBJ_BODY, name) != i+2) goto fail;
    }
    p->d = mj_makeData(m);
    if (!p->d) goto fail;
    mj_resetDataKeyframe(m, p->d, 0);
    mj_forward(m, p->d);
    *nq = (int)m->nq;
    if (render && !renderer(p)) {
        sprintf_s(error, 1024, "Could not create MuJoCo OpenGL framebuffer (%lu)", GetLastError());
        goto fail;
    }
    return p;
fail:
    plant_close(p);
    return NULL;
}

void plant_target(Plant *p, double degrees) {
    if (degrees > 0 && p->target == 0) {
        // Take away previously released capsules before the next request.
        for (int i=0; i<p->count; i++) {
            int q = 1+7*i;
            if (p->d->qpos[q+2] < p->cfg[7]) {
                memcpy(p->d->qpos+q, p->m->qpos0+q, 7*sizeof(double));
                memset(p->d->qvel+1+6*i, 0, 6*sizeof(double));
            }
        }
    }
    p->target = degrees / 90 * p->cfg[2]*mjPI/180;
    p->arrived = p->d->time + fabs(p->target-p->d->ctrl[0])/p->cfg[3] + p->cfg[4];
}

// Advance in short batches; retain beam crossings even between USB samples.
void plant_step(Plant *p, double seconds, int *sample, double *pose) {
    mjData *d = p->d;
    double dt = p->m->opt.timestep, delta = dt*p->cfg[3];
    int steps = (int)round(seconds/dt);
    for (int i=0; i<steps; i++) {
        d->ctrl[0] += fmax(-delta, fmin(delta, p->target-d->ctrl[0]));
        mj_step(p->m, d);
    }
    mjtByte groups[mjNGROUP] = {0,0,1};
    double start[3] = {-0.04, p->cfg[5], p->cfg[6]}, dir[3] = {1,0,0};
    int geom;
    double distance = mj_ray(p->m,d,start,dir,groups,0,-1,&geom,NULL);
    int blocked = distance >= 0 && distance <= 0.08;
    if (blocked && !p->blocked) p->entries++;
    p->blocked = blocked;
    p->stock = 0;
    for (int i=0; i<p->count; i++) {
        double *xyz = d->xpos + 3*(i+2);
        if (xyz[2] > p->cfg[7] && fabs(xyz[0]) < 0.025 && fabs(xyz[1]) < 0.01) p->stock++;
    }
    sample[0] = (int)round(p->stock*p->cfg[1]);
    sample[1] = blocked;
    sample[2] = p->entries;
    sample[3] = d->time >= p->arrived && fabs(d->qpos[0]-p->target) < mjPI/180;
    memcpy(pose, d->qpos, p->m->nq*sizeof(double));
}

int plant_render(Plant *p, const double *pose, unsigned char *rgb) {
    memcpy(p->d->qpos, pose, p->m->nq*sizeof(double));
    mj_forward(p->m,p->d);
    mjv_updateScene(p->m,p->d,&p->options,NULL,&p->camera,mjCAT_ALL,&p->scene);
    mjrRect rect = {0,0,640,480};
    mjr_render(rect,&p->scene,&p->context);
    mjr_readPixels(rgb,NULL,rect,&p->context);
    return mjr_getError();
}
