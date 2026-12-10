import 'dart:convert';
import 'dart:io';

import 'package:flutter_secure_storage/flutter_secure_storage.dart';

import '../../core/models/account_models.dart';

class SecureStorageService {
  static const _houPreview = bool.fromEnvironment('OSMIUM_HOU_FLEET_PREVIEW');
  static const _kAccountSessionKey = _houPreview
      ? 'osmium_account_session_v1_hou_fleet'
      : 'osmium_account_session_v1';
  static const _kFixedAccessCodeKey = 'osmium_fixed_access_code_v1';
  static const _kTemporaryCodeKey = 'osmium_temporary_code_v1';

  final FlutterSecureStorage _storage = const FlutterSecureStorage(
    aOptions: AndroidOptions(encryptedSharedPreferences: true),
    // The data-protection keychain needs keychain-access-groups, which an
    // ad-hoc signature cannot carry; the login keychain still encrypts.
    mOptions: MacOsOptions(useDataProtectionKeyChain: false),
  );

  Future<void> importHouPreviewSession(String signalingUrl) async {
    if (!_houPreview ||
        !Platform.isMacOS ||
        signalingUrl != 'wss://hou.cccat.top') {
      return;
    }
    final home = Platform.environment['HOME'];
    if (home == null) return;
    final parent = Directory(
      '$home/Library/Application Support/Osmium/HouFleetPreview',
    );
    final seed = File('${parent.path}/session.json');
    try {
      if (await FileSystemEntity.type(parent.path, followLinks: false) !=
              FileSystemEntityType.directory ||
          (await parent.stat()).mode & 0x1ff != 0x1c0 ||
          await FileSystemEntity.type(seed.path, followLinks: false) !=
              FileSystemEntityType.file) {
        return;
      }
      final stat = await seed.stat();
      if (stat.mode & 0x1ff != 0x180 || stat.size > 16384) return;
      final now = DateTime.now();
      final age = now.difference(stat.modified);
      final raw = await seed.readAsString();
      await seed.delete();
      if (age.isNegative || age > const Duration(minutes: 5)) return;
      final value = jsonDecode(raw) as Map<String, dynamic>;
      final session = AccountSessionData.fromStoredJson(value);
      if (session.userId.isEmpty ||
          !session.isStokenValid ||
          !session.isLtokenValid) {
        return;
      }
      await saveAccountSession(session).timeout(const Duration(seconds: 5));
    } catch (_) {
      // This preview can still use regular sign-in if the import fails.
    }
  }

  Future<AccountSessionData?> loadAccountSession() async {
    try {
      final raw = await _storage.read(key: _kAccountSessionKey);
      if (raw == null || raw.isEmpty) return null;
      final map = jsonDecode(raw) as Map<String, dynamic>;
      return AccountSessionData.fromStoredJson(map);
    } catch (_) {
      return null;
    }
  }

  Future<void> saveAccountSession(AccountSessionData session) async {
    await _storage.write(
      key: _kAccountSessionKey,
      value: jsonEncode(session.toJson()),
    );
  }

  Future<void> clearAccountSession() async {
    await _storage.delete(key: _kAccountSessionKey);
  }

  Future<String> loadTemporaryCode() async {
    try {
      return await _storage.read(key: _kTemporaryCodeKey) ?? '';
    } catch (_) {
      return '';
    }
  }

  Future<void> saveTemporaryCode(String code) =>
      _storage.write(key: _kTemporaryCodeKey, value: code);

  Future<String> loadFixedAccessCode() async {
    try {
      return await _storage.read(key: _kFixedAccessCodeKey) ?? '';
    } catch (_) {
      return '';
    }
  }

  Future<void> saveFixedAccessCode(String code) => code.isEmpty
      ? _storage.delete(key: _kFixedAccessCodeKey)
      : _storage.write(key: _kFixedAccessCodeKey, value: code);
}
