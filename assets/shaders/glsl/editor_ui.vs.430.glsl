#version 430

layout(binding = 0, std140) uniform EditorUiParams
{
    vec2 viewportSize;
    vec2 padding;
} _27;

layout(location = 0) in vec2 i_pos;
layout(location = 1) in vec2 i_uv;
layout(location = 2) in vec4 i_tint;
layout(location = 3) in vec4 i_shape;
layout(location = 4) in vec2 i_mode;
layout(location = 0) out vec2 _entryPointOutput_uv;
layout(location = 1) out vec4 _entryPointOutput_tint;
layout(location = 2) out vec4 _entryPointOutput_shape;
layout(location = 3) out vec2 _entryPointOutput_mode;

void main_inner()
{
    gl_Position = vec4(((i_pos.x / _27.viewportSize.x) * 2.0) - 1.0, 1.0 - ((i_pos.y / _27.viewportSize.y) * 2.0), 0.0, 1.0);
    _entryPointOutput_uv = i_uv;
    _entryPointOutput_tint = i_tint;
    _entryPointOutput_shape = i_shape;
    _entryPointOutput_mode = i_mode;
}


void main() { main_inner(); gl_Position.y = -gl_Position.y; }
