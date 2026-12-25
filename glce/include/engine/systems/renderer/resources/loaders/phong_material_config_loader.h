// SPDX-License-Identifier: MIT
// Copyright (c) 2026 chocolate-pie24

/**
 * @file phong_material_config_loader.h
 * @author chocolate-pie24
 * @brief Phong Material configuration fileを読み込み、Material設定値を生成する
 *
 * @details
 * Phong Material Config Loader moduleは、外部configuration fileを読み込み、
 * configuration textを解析してphong_material_config_tへ変換する。
 *
 * 本moduleはPhong Material Configuration Formatを所有し、
 * supported key、value representationおよびMaterial固有のsemanticを定義する。
 *
 * @section phong_material_config_loader_boundary_contract Module Boundary Contract
 *
 * Trust Boundary:
 * - 本moduleはExternal Trust Boundaryを所有する。
 * - configuration fileの内容はexternal / untrusted representationとして扱う。
 * - file contentのformatおよびMaterial configurationのsemantic validityを検証し、
 *   phong_material_config_loader_load()が成功した場合にのみ、
 *   GLCE内部のtrusted representationとして受理する。
 * - LOADER_SUCCESS以外の場合、external representationはcaller-visible outputへcommitされない。
 *
 * Ownership:
 * - 本moduleはpersistent module stateを持たない。
 * - file読み込みに使用するtemporary resourceは本moduleが管理する。
 * - callerが所有するpathおよびoutput storageのownershipを取得しない。
 * - outputのphong_material_config_tは、owned resourceを持たないvalue typeである。
 *
 * @section phong_material_config_format Phong Material Configuration Format
 *
 * File Formatの仕様は以下のドキュメントに従う。
 * - docs/asset_formats/phong_material_ja.md
 * - docs/asset_formats/phong_material_en.md
 *
 * Temporary Numeric Input Contract:
 * - 現行実装は`sscanf()`の`%f`変換を使用する。
 * - callerは、変換結果がfloatで表現不能となる数値文字列を
 *   configuration fileへ含めてはならない。
 * - この条件は変換前にautomatic validationされない。
 *   違反した場合の動作は保証されず、未定義動作が生じ得る。
 * - この制約は、将来のSafe Floating-Point Text Parsing導入までの暫定条件である。
 *
 * @par AI支援:
 * - 本DocumentationはChatGPTによる草案である。
 * - 実装コードはプロジェクト作成者が作成した。
 */
#ifndef GLCE_ENGINE_SYSTEMS_RENDERER_RESOURCES_LOADERS_PHONG_MATERIAL_CONFIG_LOADER_H
#define GLCE_ENGINE_SYSTEMS_RENDERER_RESOURCES_LOADERS_PHONG_MATERIAL_CONFIG_LOADER_H

#ifdef __cplusplus
extern "C" {
#endif

#include <stdbool.h>
#include <stdint.h>

#include "engine/base/linmath.h"

#include "engine/systems/renderer/resources/loaders/core/loader_types.h"

/**
 * @brief Phong Material configurationを保持するvalue type
 *
 * @details
 * ambient、diffuse、specularの反射係数と、shininess、config file formatのversionを保持する。
 *
 * Valid Representation:
 * - ambient、diffuse、specularのすべての成分はfiniteかつ[0.0f, 1.0f]内である。
 * - shininessはfiniteかつ0.0f以上である。
 * - config_file_versionは1である。
 *
 * `phong_material_config_is_valid()`が本typeのcanonical validityを定義する。
 */
typedef struct phong_material_config {
    vec3f_t ambient;    /**< Ambient反射係数 */
    vec3f_t diffuse;    /**< Diffuse反射係数 */
    vec3f_t specular;   /**< Specular反射係数 */
    float shininess;    /**< 鏡面反射の光沢指数 */
    uint16_t config_file_version;   /**< config file formatのversion */
} phong_material_config_t;

/**
 * @brief Configuration fileを読み込み、Phong Material設定値を生成する
 *
 * @details
 * config_fullpath_で指定されたfileを、Phong Material Configuration Formatに
 * 従って解析し、validなphong_material_config_tを生成する。
 *
 * @par Public API Contract
 *
 * Output Contract:
 * - LOADER_SUCCESSの場合、out_config_にcanonical validityを満たす値を格納する。
 * - LOADER_SUCCESS以外の場合、out_config_の既存内容は変更しない。
 *
 * Lifetime / Ownership:
 * - config_fullpath_は呼び出し中だけ参照し、保持しない。
 * - out_config_はcaller-owned storageであり、ownershipを取得しない。
 * - temporary resourceのlifetimeは本API内で管理する。
 *
 * @param[in] config_fullpath_
 *            読み込むconfiguration fileのNUL terminated path。
 *            NULLまたはempty stringは許可しない。
 * @param[out] out_config_
 *             生成したconfigurationの格納先。NULLは許可しない。
 *
 * @retval LOADER_SUCCESS
 *         configurationの読み込み、解析およびvalidationに成功した。
 * @retval LOADER_INVALID_ARGUMENT
 *         public API argumentがcontractを満たしていない。
 * @retval LOADER_UNSUPPORTED_FILE
 *         file contentがConfiguration FormatまたはMaterialのsemantic条件を満たしていない。
 * @return 上記以外では、file access、temporary resource operation等に対応する
 *         loader layer result codeを返す。
 *
 * @pre config_fullpath_は、API実行中に読み取り可能なNUL terminated stringを
 *      参照していなければならない。
 * @pre out_config_は、API実行中に書き込み可能な
 *      phong_material_config_t storageを参照していなければならない。
 *
 * @post LOADER_SUCCESSの場合、
 *       `phong_material_config_is_valid(out_config_) == true`が成立する。
 * @post LOADER_SUCCESS以外の場合、out_config_の既存内容は変更されない。
 */
loader_result_t phong_material_config_loader_load(const char* config_fullpath_, phong_material_config_t* out_config_);

/**
 * @brief phong_material_config_tのcanonical validityを判定する
 *
 * @details
 * Material configuration valueがGLCE内部で使用可能なsemantic representationかを判定する。
 *
 * Validity Definition:
 * - config_はNULLではない。
 * - ambient、diffuse、specularの各成分はfiniteかつ[0.0f, 1.0f]内である。
 * - shininessはfiniteかつ0.0f以上である。
 * - config_file_versionは1である。
 *
 * Validation Scope:
 * - configuration fileのsyntax、supported key、required field、duplicate key等の
 *   file-level validityは検査しない。
 * - storageのlifetimeやaddressabilityは検査しない。
 *
 * @param[in] config_ 判定対象のPhong Material configuration
 *
 * @retval true  validなphong_material_config_tである。
 * @retval false invalidなphong_material_config_tである、またはconfig_がNULL。
 *
 * @pre config_が非NULLの場合、読み取り可能かつlifetime内の
 *      phong_material_config_t storageを参照していなければならない。
 * @post config_の内容を変更しない。
 */
bool phong_material_config_is_valid(const phong_material_config_t* config_);

#ifdef __cplusplus
}
#endif
#endif
