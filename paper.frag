#version 140
uniform sampler2D sourceFrame;
uniform sampler2D fiber;
uniform vec4 settings; // tone, grayscale, grain, dim
uniform float ink;
out vec4 fragColor;

vec2 warmth(float t) {
    if (t <= .001) return vec2(1.);
    vec2 a = vec2(.8763, .6857), b = vec2(.7524, .4510);
    vec2 c = vec2(.6577, .3195), d = vec2(.4986, .1597);
    if (t <= .25) return mix(vec2(1.), a, t/.25);
    if (t <= .50) return mix(a, b, (t-.25)/.25);
    if (t <= .70) return mix(b, c, (t-.50)/.20);
    return mix(c, d, (t-.70)/.30);
}
vec3 decodeRGB(vec3 x) {
    return mix(x/12.92, pow((x+.055)/1.055, vec3(2.4)), greaterThan(x,vec3(.04045)));
}
vec3 encodeRGB(vec3 x) {
    return mix(12.92*x, 1.055*pow(x,vec3(1./2.4))-.055, greaterThan(x,vec3(.0031308)));
}
void main() {
    ivec2 p = ivec2(gl_FragCoord.xy);
    vec4 src = texelFetch(sourceFrame,p,0);
    vec3 color = src.rgb;
    if (settings.z > 0.) {
        vec4 grain = texture(fiber, gl_FragCoord.xy / vec2(textureSize(fiber,0)));
        // KWin uploads premultiplied RGBA.
        color = color*(1.-settings.z*grain.a) + settings.z*grain.rgb;
    }
    // Approximate the matte overlay by lifting the darkest tones.
    color += ink * (1.-color);
    color = decodeRGB(color);
    color = mix(color, vec3(dot(color,vec3(.3,.59,.11))), settings.y);
    float t = min(1., settings.x*2.);
    if (t > .001)
        color.gb *= vec2(.764,.602) - vec2(.4053,.6827)*max(0.,t-.25);
    color.gb *= warmth(max(0.,settings.x*2.-1.));
    fragColor = vec4(encodeRGB(color)*(1.-.85*settings.w),src.a);
}
