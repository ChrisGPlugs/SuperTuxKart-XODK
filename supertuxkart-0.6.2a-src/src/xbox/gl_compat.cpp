// SuperTuxKart for XODK: OpenGL 1.x entry points that XODK v0.1.7's <GL/gl.h> declares but its library does not define.
//
// - glPushAttrib / glPopAttrib: STK's menus and race HUD push GL state around their 2D drawing each frame. This keeps
//   the attribute groups it pushes, built on glGet* and glIsEnabled:
//     GL_ENABLE_BIT          the capabilities STK and PLIB use (list below)
//     GL_LIGHTING_BIT        lighting and light enables, shade model, colour material (enable, face, mode), and the
//                            front and back materials. Light parameters (colours, positions) are NOT kept: nothing
//                            STK does inside a push changes them.
//     GL_COLOR_BUFFER_BIT    alpha test, blending, dither, logic op, colour write mask, clear colour
//     GL_DEPTH_BUFFER_BIT    depth test, function, write mask, clear depth
//     GL_STENCIL_BUFFER_BIT  stencil test, function, operations, write mask, clear value
//     GL_LINE_BIT            line width, smoothing, stipple
//     GL_POLYGON_BIT         culling, front face, polygon modes, polygon offset
//   Any other bit is named once on the debug output and not kept.
// - glPushClientAttrib / glPopClientAttrib (GL_CLIENT_VERTEX_ARRAY_BIT): PLIB's highlight and pick paths (ssgVtxArray),
//   which STK does not call.
// - glPushName / glPopName / glLoadName: PLIB's pick paths. XODK has no GL_SELECT render mode, and GL ignores the name
//   stack in any other mode, so these do nothing, as GL says.
//
// If XODK adds any of these, the link fails with a duplicate symbol: then delete it here.

#include <GL/gl.h>

#include <cstdio>
#include <vector>

namespace {

const GLenum ENABLE_CAPS[] = {
    GL_ALPHA_TEST,  GL_BLEND,      GL_COLOR_MATERIAL, GL_CULL_FACE,    GL_DEPTH_TEST,  GL_DITHER,
    GL_FOG,         GL_LIGHTING,   GL_LIGHT0,         GL_LIGHT1,       GL_LIGHT2,      GL_LIGHT3,
    GL_LIGHT4,      GL_LIGHT5,     GL_LIGHT6,         GL_LIGHT7,       GL_LINE_SMOOTH, GL_LINE_STIPPLE,
    GL_NORMALIZE,   GL_POLYGON_OFFSET_FILL, GL_POLYGON_OFFSET_LINE, GL_POLYGON_OFFSET_POINT, GL_SCISSOR_TEST,
    GL_STENCIL_TEST, GL_TEXTURE_2D, GL_TEXTURE_GEN_S, GL_TEXTURE_GEN_T, GL_TEXTURE_GEN_R, GL_TEXTURE_GEN_Q,
    GL_CLIP_PLANE0, GL_CLIP_PLANE1, GL_CLIP_PLANE2, GL_CLIP_PLANE3, GL_CLIP_PLANE4, GL_CLIP_PLANE5,
};
constexpr int NUM_ENABLE_CAPS = sizeof(ENABLE_CAPS) / sizeof(ENABLE_CAPS[0]);

const GLenum MATERIAL_PARAMS[] = {GL_AMBIENT, GL_DIFFUSE, GL_SPECULAR, GL_EMISSION, GL_SHININESS};

constexpr GLbitfield KEPT_BITS = GL_ENABLE_BIT | GL_LIGHTING_BIT | GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT |
                                 GL_STENCIL_BUFFER_BIT | GL_LINE_BIT | GL_POLYGON_BIT;

struct Attributes {
    GLbitfield mask = 0;
    GLboolean enabled[NUM_ENABLE_CAPS] = {};
    // GL_LIGHTING_BIT
    GLboolean lighting = 0, color_material = 0, lights[8] = {};
    GLint shade_model = 0, color_material_face = 0, color_material_mode = 0;
    GLfloat material[2][5][4] = {};
    // GL_COLOR_BUFFER_BIT
    GLboolean alpha_test = 0, blend = 0, dither = 0, logic_op = 0, color_mask[4] = {};
    GLint alpha_func = 0, blend_src = 0, blend_dst = 0, logic_op_mode = 0;
    GLfloat alpha_ref = 0, clear_color[4] = {};
    // GL_DEPTH_BUFFER_BIT
    GLboolean depth_test = 0, depth_mask = 0;
    GLint depth_func = 0;
    GLfloat clear_depth = 0;
    // GL_STENCIL_BUFFER_BIT
    GLboolean stencil_test = 0;
    GLint stencil_func = 0, stencil_ref = 0, stencil_value_mask = 0, stencil_fail = 0, stencil_zfail = 0,
          stencil_zpass = 0, stencil_write_mask = 0, clear_stencil = 0;
    // GL_LINE_BIT
    GLboolean line_smooth = 0, line_stipple = 0;
    GLfloat line_width = 0;
    GLint line_stipple_pattern = 0, line_stipple_repeat = 0;
    // GL_POLYGON_BIT
    GLboolean cull_face = 0, offset_fill = 0, offset_line = 0, offset_point = 0;
    GLint cull_face_mode = 0, front_face = 0, polygon_mode[2] = {};
    GLfloat offset_factor = 0, offset_units = 0;
};

std::vector<Attributes> g_attribute_stack;

struct ClientAttributes {
    GLbitfield mask = 0;
    GLboolean vertex = 0, normal = 0, color = 0, texcoord = 0;
    GLint vertex_size = 0, vertex_type = 0, vertex_stride = 0;
    GLint normal_type = 0, normal_stride = 0;
    GLint color_size = 0, color_type = 0, color_stride = 0;
    GLint texcoord_size = 0, texcoord_type = 0, texcoord_stride = 0;
    GLvoid *vertex_pointer = nullptr, *normal_pointer = nullptr, *color_pointer = nullptr, *texcoord_pointer = nullptr;
};

std::vector<ClientAttributes> g_client_attribute_stack;

void SetEnabled(GLenum cap, GLboolean on)
{
    if (on)
        glEnable(cap);
    else
        glDisable(cap);
}

// Names once each mask bit the emulation does not keep, and once each glGet that XODK refused.
void ReportOnce(GLbitfield unkept, const char *what)
{
    static GLbitfield reported = 0;
    if (unkept & ~reported) {
        printf("STK: %s: attribute bits 0x%x are not kept on XODK\n", what, unkept & ~reported);
        reported |= unkept;
    }
}

void CheckErrorsOnce(const char *what)
{
    static bool reported = false;
    GLenum error = glGetError();
    if (error != GL_NO_ERROR && !reported) {
        printf("STK: %s: XODK's OpenGL gave error 0x%x for a state query; that state may not be restored\n", what,
               error);
        reported = true;
    }
}

} // namespace

extern "C" {

void APIENTRY glPushAttrib(GLbitfield mask)
{
    ReportOnce(mask & ~KEPT_BITS, "glPushAttrib");
    while (glGetError() != GL_NO_ERROR) {
    }
    Attributes a;
    a.mask = mask;
    if (mask & GL_ENABLE_BIT)
        for (int i = 0; i < NUM_ENABLE_CAPS; i++)
            a.enabled[i] = glIsEnabled(ENABLE_CAPS[i]);
    if (mask & GL_LIGHTING_BIT) {
        a.lighting = glIsEnabled(GL_LIGHTING);
        a.color_material = glIsEnabled(GL_COLOR_MATERIAL);
        for (int i = 0; i < 8; i++)
            a.lights[i] = glIsEnabled(GL_LIGHT0 + i);
        glGetIntegerv(GL_SHADE_MODEL, &a.shade_model);
        glGetIntegerv(GL_COLOR_MATERIAL_FACE, &a.color_material_face);
        glGetIntegerv(GL_COLOR_MATERIAL_PARAMETER, &a.color_material_mode);
        for (int face = 0; face < 2; face++)
            for (int p = 0; p < 5; p++)
                glGetMaterialfv(face ? GL_BACK : GL_FRONT, MATERIAL_PARAMS[p], a.material[face][p]);
    }
    if (mask & GL_COLOR_BUFFER_BIT) {
        a.alpha_test = glIsEnabled(GL_ALPHA_TEST);
        a.blend = glIsEnabled(GL_BLEND);
        a.dither = glIsEnabled(GL_DITHER);
        a.logic_op = glIsEnabled(GL_COLOR_LOGIC_OP);
        glGetIntegerv(GL_ALPHA_TEST_FUNC, &a.alpha_func);
        glGetFloatv(GL_ALPHA_TEST_REF, &a.alpha_ref);
        glGetIntegerv(GL_BLEND_SRC, &a.blend_src);
        glGetIntegerv(GL_BLEND_DST, &a.blend_dst);
        glGetIntegerv(GL_LOGIC_OP_MODE, &a.logic_op_mode);
        glGetBooleanv(GL_COLOR_WRITEMASK, a.color_mask);
        glGetFloatv(GL_COLOR_CLEAR_VALUE, a.clear_color);
    }
    if (mask & GL_DEPTH_BUFFER_BIT) {
        a.depth_test = glIsEnabled(GL_DEPTH_TEST);
        glGetIntegerv(GL_DEPTH_FUNC, &a.depth_func);
        glGetBooleanv(GL_DEPTH_WRITEMASK, &a.depth_mask);
        glGetFloatv(GL_DEPTH_CLEAR_VALUE, &a.clear_depth);
    }
    if (mask & GL_STENCIL_BUFFER_BIT) {
        a.stencil_test = glIsEnabled(GL_STENCIL_TEST);
        glGetIntegerv(GL_STENCIL_FUNC, &a.stencil_func);
        glGetIntegerv(GL_STENCIL_REF, &a.stencil_ref);
        glGetIntegerv(GL_STENCIL_VALUE_MASK, &a.stencil_value_mask);
        glGetIntegerv(GL_STENCIL_FAIL, &a.stencil_fail);
        glGetIntegerv(GL_STENCIL_PASS_DEPTH_FAIL, &a.stencil_zfail);
        glGetIntegerv(GL_STENCIL_PASS_DEPTH_PASS, &a.stencil_zpass);
        glGetIntegerv(GL_STENCIL_WRITEMASK, &a.stencil_write_mask);
        glGetIntegerv(GL_STENCIL_CLEAR_VALUE, &a.clear_stencil);
    }
    if (mask & GL_LINE_BIT) {
        a.line_smooth = glIsEnabled(GL_LINE_SMOOTH);
        a.line_stipple = glIsEnabled(GL_LINE_STIPPLE);
        glGetFloatv(GL_LINE_WIDTH, &a.line_width);
        glGetIntegerv(GL_LINE_STIPPLE_PATTERN, &a.line_stipple_pattern);
        glGetIntegerv(GL_LINE_STIPPLE_REPEAT, &a.line_stipple_repeat);
    }
    if (mask & GL_POLYGON_BIT) {
        a.cull_face = glIsEnabled(GL_CULL_FACE);
        a.offset_fill = glIsEnabled(GL_POLYGON_OFFSET_FILL);
        a.offset_line = glIsEnabled(GL_POLYGON_OFFSET_LINE);
        a.offset_point = glIsEnabled(GL_POLYGON_OFFSET_POINT);
        glGetIntegerv(GL_CULL_FACE_MODE, &a.cull_face_mode);
        glGetIntegerv(GL_FRONT_FACE, &a.front_face);
        glGetIntegerv(GL_POLYGON_MODE, a.polygon_mode);
        glGetFloatv(GL_POLYGON_OFFSET_FACTOR, &a.offset_factor);
        glGetFloatv(GL_POLYGON_OFFSET_UNITS, &a.offset_units);
    }
    CheckErrorsOnce("glPushAttrib");
    g_attribute_stack.push_back(a);
}

void APIENTRY glPopAttrib(void)
{
    if (g_attribute_stack.empty())
        return;
    const Attributes a = g_attribute_stack.back();
    g_attribute_stack.pop_back();

    if (a.mask & GL_ENABLE_BIT)
        for (int i = 0; i < NUM_ENABLE_CAPS; i++)
            SetEnabled(ENABLE_CAPS[i], a.enabled[i]);
    if (a.mask & GL_LIGHTING_BIT) {
        // Colour material off while the materials are put back, so that glColorMaterial's face and mode take effect
        // without the current colour overwriting them.
        glDisable(GL_COLOR_MATERIAL);
        for (int face = 0; face < 2; face++)
            for (int p = 0; p < 5; p++)
                glMaterialfv(face ? GL_BACK : GL_FRONT, MATERIAL_PARAMS[p], a.material[face][p]);
        glColorMaterial(a.color_material_face, a.color_material_mode);
        SetEnabled(GL_COLOR_MATERIAL, a.color_material);
        SetEnabled(GL_LIGHTING, a.lighting);
        for (int i = 0; i < 8; i++)
            SetEnabled(GL_LIGHT0 + i, a.lights[i]);
        glShadeModel(a.shade_model);
    }
    if (a.mask & GL_COLOR_BUFFER_BIT) {
        SetEnabled(GL_ALPHA_TEST, a.alpha_test);
        SetEnabled(GL_BLEND, a.blend);
        SetEnabled(GL_DITHER, a.dither);
        SetEnabled(GL_COLOR_LOGIC_OP, a.logic_op);
        glAlphaFunc(a.alpha_func, a.alpha_ref);
        glBlendFunc(a.blend_src, a.blend_dst);
        glLogicOp(a.logic_op_mode);
        glColorMask(a.color_mask[0], a.color_mask[1], a.color_mask[2], a.color_mask[3]);
        glClearColor(a.clear_color[0], a.clear_color[1], a.clear_color[2], a.clear_color[3]);
    }
    if (a.mask & GL_DEPTH_BUFFER_BIT) {
        SetEnabled(GL_DEPTH_TEST, a.depth_test);
        glDepthFunc(a.depth_func);
        glDepthMask(a.depth_mask);
        glClearDepth(a.clear_depth);
    }
    if (a.mask & GL_STENCIL_BUFFER_BIT) {
        SetEnabled(GL_STENCIL_TEST, a.stencil_test);
        glStencilFunc(a.stencil_func, a.stencil_ref, a.stencil_value_mask);
        glStencilOp(a.stencil_fail, a.stencil_zfail, a.stencil_zpass);
        glStencilMask(a.stencil_write_mask);
        glClearStencil(a.clear_stencil);
    }
    if (a.mask & GL_LINE_BIT) {
        SetEnabled(GL_LINE_SMOOTH, a.line_smooth);
        SetEnabled(GL_LINE_STIPPLE, a.line_stipple);
        glLineWidth(a.line_width);
        glLineStipple(a.line_stipple_repeat, static_cast<GLushort>(a.line_stipple_pattern));
    }
    if (a.mask & GL_POLYGON_BIT) {
        SetEnabled(GL_CULL_FACE, a.cull_face);
        SetEnabled(GL_POLYGON_OFFSET_FILL, a.offset_fill);
        SetEnabled(GL_POLYGON_OFFSET_LINE, a.offset_line);
        SetEnabled(GL_POLYGON_OFFSET_POINT, a.offset_point);
        glCullFace(a.cull_face_mode);
        glFrontFace(a.front_face);
        glPolygonMode(GL_FRONT, a.polygon_mode[0]);
        glPolygonMode(GL_BACK, a.polygon_mode[1]);
        glPolygonOffset(a.offset_factor, a.offset_units);
    }
    CheckErrorsOnce("glPopAttrib");
}

void APIENTRY glPushClientAttrib(GLbitfield mask)
{
    ReportOnce(mask & ~GL_CLIENT_VERTEX_ARRAY_BIT, "glPushClientAttrib");
    ClientAttributes a;
    a.mask = mask;
    if (mask & GL_CLIENT_VERTEX_ARRAY_BIT) {
        a.vertex = glIsEnabled(GL_VERTEX_ARRAY);
        a.normal = glIsEnabled(GL_NORMAL_ARRAY);
        a.color = glIsEnabled(GL_COLOR_ARRAY);
        a.texcoord = glIsEnabled(GL_TEXTURE_COORD_ARRAY);
        glGetIntegerv(GL_VERTEX_ARRAY_SIZE, &a.vertex_size);
        glGetIntegerv(GL_VERTEX_ARRAY_TYPE, &a.vertex_type);
        glGetIntegerv(GL_VERTEX_ARRAY_STRIDE, &a.vertex_stride);
        glGetPointerv(GL_VERTEX_ARRAY_POINTER, &a.vertex_pointer);
        glGetIntegerv(GL_NORMAL_ARRAY_TYPE, &a.normal_type);
        glGetIntegerv(GL_NORMAL_ARRAY_STRIDE, &a.normal_stride);
        glGetPointerv(GL_NORMAL_ARRAY_POINTER, &a.normal_pointer);
        glGetIntegerv(GL_COLOR_ARRAY_SIZE, &a.color_size);
        glGetIntegerv(GL_COLOR_ARRAY_TYPE, &a.color_type);
        glGetIntegerv(GL_COLOR_ARRAY_STRIDE, &a.color_stride);
        glGetPointerv(GL_COLOR_ARRAY_POINTER, &a.color_pointer);
        glGetIntegerv(GL_TEXTURE_COORD_ARRAY_SIZE, &a.texcoord_size);
        glGetIntegerv(GL_TEXTURE_COORD_ARRAY_TYPE, &a.texcoord_type);
        glGetIntegerv(GL_TEXTURE_COORD_ARRAY_STRIDE, &a.texcoord_stride);
        glGetPointerv(GL_TEXTURE_COORD_ARRAY_POINTER, &a.texcoord_pointer);
    }
    g_client_attribute_stack.push_back(a);
}

void APIENTRY glPopClientAttrib(void)
{
    if (g_client_attribute_stack.empty())
        return;
    const ClientAttributes a = g_client_attribute_stack.back();
    g_client_attribute_stack.pop_back();
    if (!(a.mask & GL_CLIENT_VERTEX_ARRAY_BIT))
        return;
    glVertexPointer(a.vertex_size, a.vertex_type, a.vertex_stride, a.vertex_pointer);
    glNormalPointer(a.normal_type, a.normal_stride, a.normal_pointer);
    glColorPointer(a.color_size, a.color_type, a.color_stride, a.color_pointer);
    glTexCoordPointer(a.texcoord_size, a.texcoord_type, a.texcoord_stride, a.texcoord_pointer);
    (a.vertex ? glEnableClientState : glDisableClientState)(GL_VERTEX_ARRAY);
    (a.normal ? glEnableClientState : glDisableClientState)(GL_NORMAL_ARRAY);
    (a.color ? glEnableClientState : glDisableClientState)(GL_COLOR_ARRAY);
    (a.texcoord ? glEnableClientState : glDisableClientState)(GL_TEXTURE_COORD_ARRAY);
}

void APIENTRY glPushName(GLuint) {}
void APIENTRY glPopName(void) {}
void APIENTRY glLoadName(GLuint) {}

} // extern "C"
