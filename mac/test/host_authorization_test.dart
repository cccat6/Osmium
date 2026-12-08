import 'dart:io' show Platform;

import 'package:flutter_test/flutter_test.dart';
import 'package:osmium_mac/core/models/osmium_settings.dart';
import 'package:osmium_mac/services/engine/osmium_engine.dart';
import 'package:osmium_mac/services/engine/platform_bridge.dart';
import 'package:osmium_mac/services/session/host_session_controller.dart';
import 'package:osmium_mac/services/signaling/signaling_client.dart';

void main() {
  group('macOS host authorization', skip: !Platform.isMacOS, () {
    late _Bridge bridge;
    late _Signaling signaling;
    late HostSessionController host;

    setUp(() {
      bridge = _Bridge();
      signaling = _Signaling();
      host = HostSessionController(
        signaling,
        _AvailableEngine(),
        bridge,
        OsmiumSettings.new,
      );
    });

    tearDown(() {
      host.dispose();
      signaling.dispose();
    });

    test('enables incoming connections on startup without prompting', () async {
      await host.refreshMacAuthorization();

      expect(bridge.requests, [false]);
      expect(host.enabled, isTrue);
      expect(host.needsMacAuthorization, isFalse);
      expect(signaling.published, [true]);
    });

    test('opens only the missing permission and rechecks on return', () async {
      bridge.permission = 'screen';
      await host.refreshMacAuthorization();
      expect(host.enabled, isFalse);
      expect(host.needsMacAuthorization, isTrue);
      expect(signaling.published, isEmpty);

      await host.requestMacAuthorization();
      expect(bridge.opened, ['screen']);

      bridge.permission = 'input';
      await host.requestMacAuthorization();
      expect(bridge.opened, ['screen', 'input']);
      expect(host.enabled, isFalse);

      bridge.permission = 'ready';
      await host.refreshMacAuthorization();
      expect(bridge.requests, [false, true, true, false]);
      expect(host.enabled, isTrue);
      expect(host.needsMacAuthorization, isFalse);
      expect(signaling.published, [true]);
    });

    test('stops accepting connections when permissions are removed', () async {
      await host.refreshMacAuthorization();
      bridge.permission = 'input';

      await host.refreshMacAuthorization();

      expect(host.enabled, isFalse);
      expect(host.needsMacAuthorization, isTrue);
      expect(bridge.requests, [false, false]);
      expect(signaling.published, [true, false]);
    });

    test(
      'an unavailable background check leaves the last state intact',
      () async {
        bridge.permission = null;
        await host.refreshMacAuthorization();
        expect(host.enabled, isFalse);
        expect(signaling.published, isEmpty);

        bridge.permission = 'ready';
        await host.refreshMacAuthorization();
        bridge.permission = null;
        await host.refreshMacAuthorization();

        expect(host.enabled, isTrue);
        expect(host.needsMacAuthorization, isFalse);
        expect(signaling.published, [true]);
      },
    );
  });
}

class _Bridge extends PlatformBridge {
  String? permission = 'ready';
  final requests = <bool>[];
  final opened = <String>[];

  @override
  Future<String?> hostPermissions({
    bool request = false,
    bool input = true,
    bool remember = false,
  }) async {
    requests.add(request);
    return permission;
  }

  @override
  Future<bool> openHostPermissionSettings(String permission) async {
    opened.add(permission);
    return true;
  }
}

class _AvailableEngine extends Fake implements OsmiumEngine {
  @override
  bool get isAvailable => true;

  @override
  void destroyAllVirtualDisplays() {}
}

class _Signaling extends SignalingClient {
  final published = <bool>[];

  @override
  void setAllowRemote(bool enabled) => published.add(enabled);
}
