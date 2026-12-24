#version 330 core

struct Material {
    vec3 ambient;
    vec3 diffuse;
    vec3 specular;
    float shininess;
};

in vec3 view_normal;
in vec3 view_position;
in vec2 tex_coords;
in vec3 view_tangent;
flat in float tangent_handedness;

out vec4 out_color;

uniform float g_directional_light_intensity;
uniform vec3 g_directional_light_color;
uniform vec3 g_directional_light_direction;

uniform float g_ambient_light_intensity;
uniform vec3 g_ambient_light_color;

uniform Material g_material;

uniform sampler2D g_diffuse_map;
uniform sampler2D g_specular_map;
uniform sampler2D g_normal_map;

void main() {
    // Tangent Space(表面局所座標系)に属する任意のベクトルをView Spaceへ変換するTBNマトリックスの計算(X: Tangent, Y: Bitangent, Z: Normal)
    // T, B, Nは全てview座標系で定義されているため、normal_mapから取得した法線(x, y, z)をview座標系で表現する場合、xT + yB + zNで計算できる
    vec3 N = normalize(view_normal);
    vec3 T = normalize(view_tangent - N * dot(N, view_tangent));    // view_tangentとNの内積を求め、それにNを乗じることでN方向への射影ベクトルを求める
                                                                    // view_tangentから射影ベクトルを引くことでNに直交するベクトルを求め、正規化する
    vec3 B = cross(N, T) * tangent_handedness;                      // NとTの外積によって両者に直交するBitangentを求める
                                                                    // tangent_handedness(+1.0または-1.0)を乗じることで、UV座標の向きに対応したBitangentの方向を復元する
    mat3 TBN = mat3(T, B, N);
    vec3 tangent_normal = texture(g_normal_map, tex_coords).rgb;    // Normal MapはTangent Space上の法線の各成分(-1.0～1.0)を0.0～1.0の範囲へ変換し、RGB各成分(0～255)として記録している
                                                                    // texture()はRGB8の各成分を0.0～1.0の範囲に正規化して返す
    tangent_normal = tangent_normal * 2.0 - 1.0;                    // エンコードされた法線の各成分を-1.0～1.0の範囲へ復元する
    vec3 normal = normalize(TBN * tangent_normal);                  // Tangent SpaceからView Spaceへ法線を変換

    vec3 directional_light_direction = normalize(g_directional_light_direction);

    // 内積によってnormalをdirectional_light_directionに射影した長さを計算
    // 値が大きいほど法線が光源の方向を向いており、光が強く当たる
    float diffuse_factor = max(dot(normal, directional_light_direction), 0.0);

    // g_material.diffuse: RGB各成分に対する拡散反射係数（0.0～1.0）
    // g_directional_light_color: 光源のRGB各成分の相対強度（0.0～1.0）
    // g_directional_light_intensity: 光源の強度
    // diffuse_factor: 面が光源に対してどれだけ正面を向いているか
    vec3 diffuse_color = g_material.diffuse * g_directional_light_color * g_directional_light_intensity * diffuse_factor;

    vec3 ambient_color = g_material.ambient * g_ambient_light_color * g_ambient_light_intensity;

    vec3 specular_color = vec3(0.0);
    if(diffuse_factor > 0.0 && g_material.shininess > 0.0) {
        vec3 view_direction = normalize(-view_position);    // view座標系なのでカメラが原点にあるため、-1をかけるとview_directionになる
        vec3 reflect_direction = reflect(-directional_light_direction, normal); // reflect(I, N)は、入射方向Iを法線Nに対して反射した方向を返す

        // まず内積によって、反射方向と視線方向の一致度を求め、その一致度をshininessで累乗することで、ハイライトの広がりを制御する
        float specular_factor = pow(max(dot(reflect_direction, view_direction), 0.0), g_material.shininess);

        specular_color = g_material.specular * g_directional_light_color * g_directional_light_intensity * specular_factor;
    }

    vec3 diffuse_tex_color = texture(g_diffuse_map, tex_coords).rgb;
    vec3 specular_tex_color = texture(g_specular_map, tex_coords).rgb;

    // Textureの色は物体によって反射される光の割合なので、加算ではなく乗算する
    vec3 color = (diffuse_color + ambient_color) * diffuse_tex_color + specular_color * specular_tex_color;

    out_color = vec4(color, 1.0);
}
