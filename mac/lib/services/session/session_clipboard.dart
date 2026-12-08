import 'dart:async';
import 'dart:developer' as developer;
import 'dart:io';
import 'dart:typed_data';

import '../engine/platform_bridge.dart';
import 'aux_channel.dart';

class SessionClipboard {
  SessionClipboard({
    required this._platform,
    required this._channel,
    required this._canShare,
    required this._canWatch,
    String? peerDevice,
    Duration Function()? cacheIdle,
  }) : _peerDevice = peerDevice, _cacheIdle = cacheIdle {
    _channel.clipboardCopyRequested = (request) {
      _copyIntent = (request, _revision, _clock.elapsedMilliseconds + 2000, null);
    };
    _channel.readClipboardRevision = () async {
      final snapshot = await _platform.readSessionClipboard(includeTextAndImage: false);
      if (snapshot != null) _observe(snapshot);
      return snapshot?['revision'] as int?;
    };
    _timer = Timer.periodic(const Duration(milliseconds: 250), (_) => _poll());
  }

  final PlatformBridge _platform;
  final AuxTransferChannel _channel;
  final bool Function() _canShare;
  final bool Function() _canWatch;
  final String? _peerDevice;
  final Duration Function()? _cacheIdle;
  final Stopwatch _clock = Stopwatch()..start();
  (int, int?, int, int?)? _copyIntent;

  static Future<void> _writeQueue = Future.value();
  static int? _publishedRevision;
  static ClipboardVersion? _publishedVersion;
  static ({Object value, ClipboardVersion version, SessionClipboard source})? _exchange;
  static Timer? _exchangeIdle;

  static void _forgetExchange() {
    _exchangeIdle?.cancel();
    _exchangeIdle = null;
    _exchange = null;
  }

  void _keepExchange() {
    _exchangeIdle?.cancel();
    _exchangeIdle = Timer(_cacheIdle?.call() ?? const Duration(minutes: 2), _forgetExchange);
  }

  static void _observe(Map<Object?, Object?> snapshot) {
    final revision = snapshot['revision'] as int?;
    if (_publishedRevision == revision || revision == null) return;
    AuxTransferChannel.retireClipboardFiles(revision);
    final known = _publishedRevision != null;
    _publishedRevision = revision;
    _publishedVersion = known && snapshot['remote'] != true
        ? ClipboardVersion(DateTime.now().millisecondsSinceEpoch, revision)
        : null;
    _forgetExchange();
  }

  Future<bool> writeIncoming(Object value, ClipboardVersion? version, {int? fileRevisionAtStart}) {
    final done = _writeQueue.then((_) async {
      final file = value is List<String>;
      if (_timer == null || !(file ? _channel.canReceiveFile : _channel.canSendClipboard)) return false;
      final before = await _platform.readSessionClipboard(includeTextAndImage: false);
      final revision = before?['revision'] as int?;
      if (before == null || revision == null) return false;
      _observe(before);
      if (file && version == null && fileRevisionAtStart != revision) return true;
      final current = _publishedVersion;
      if (version != null && current != null && !version.winsOver(current)) return true;
      if (_timer == null) return false;
      final written = await _platform.writeSessionClipboard(value, expectedRevision: revision);
      if (written == null) return false;
      _publishedRevision = written;
      AuxTransferChannel.retireClipboardFiles(written);
      _publishedVersion = version;
      _forgetExchange();
      final peer = _peerDevice;
      if (!file && version != null && version.request > 0 && peer != null) {
        _exchange = (value: value, version: version.withRequest(0), source: this);
        _keepExchange();
      }
      return true;
    });
    _writeQueue = done.then<void>((_) {}, onError: (Object _) {});
    return done;
  }
  Timer? _timer;
  int? _revision;
  bool _polling = false;
  int _generation = 0;
  int? _readRetryRevision;
  int _readAttempts = 0;
  static const _maxAttempts = 3;

  bool get _active => _timer != null && _canShare();

  Future<void> _poll() async {
    if (!_active ||
        (!_channel.canSendClipboard && !_channel.canAutomaticallySendFile)) {
      _revision = null;
      return;
    }
    if (_polling || !_canWatch()) return;
    _polling = true;
    final readGeneration = _generation;
    try {
      final snapshot = await _platform.readSessionClipboard(
        previousRevision: _revision,
        includeTextAndImage: _channel.canSendClipboard,
        includeFiles: _channel.canAutomaticallySendFile,
      );
      if (!_active || !_canWatch() || readGeneration != _generation || snapshot == null) return;
      final revision = snapshot['revision'] as int?;
      if (revision == _revision) return;
      if (snapshot['retry'] == true) {
        if (revision != _readRetryRevision) {
          _readRetryRevision = revision;
          _readAttempts = 0;
          _generation++;
        }
        if (++_readAttempts >= _maxAttempts) {
          _revision = revision;
          developer.log('Clipboard sync stopped: could not read the selected format',
              name: 'osmium.clipboard');
        }
        return;
      }
      _readRetryRevision = null;
      _revision = revision;
      _observe(snapshot);
      final generation = ++_generation;
      final exchange = _exchange;
      final peer = _peerDevice;
      if (snapshot['remote'] == true) {
        if (exchange != null && peer != null && exchange.source._peerDevice != peer) {
          final value = exchange.value;
          final contents = switch (value) {
            String text => <Object?, Object?>{'text': text},
            Uint8List bmp => <Object?, Object?>{'bmp': bmp},
            Map<Object?, Object?> formats => formats,
            _ => <Object?, Object?>{},
          };
          _keepExchange();
          unawaited(_sendContent(contents, generation, exchange.version));
        }
        return;
      }
      final paths = (snapshot['paths'] as List?)?.whereType<String>().toList();
      if (paths != null && paths.isNotEmpty && _channel.canSendFile) {
        unawaited(_sendFiles(paths, generation, _version(revision)));
      } else {
        unawaited(_sendContent(snapshot, generation, _version(revision)));
      }
    } on Exception {
      // A copied file can disappear before the transfer starts.
    } finally {
      _polling = false;
    }
  }

  Future<bool> push() async {
    if (!_active || !_channel.canSendClipboard) return false;
    final generation = ++_generation;
    for (var attempt = 1; attempt <= _maxAttempts && _active; attempt++) {
      Map<Object?, Object?>? snapshot;
      try {
        snapshot = await _platform.readSessionClipboard(manual: true);
      } on Exception {
        // Native clipboard access can briefly fail during a local copy.
      }
      if (!_active || generation != _generation) return false;
      if (snapshot != null && snapshot['retry'] != true) {
        if (snapshot['remote'] == true) return false;
        _revision = snapshot['revision'] as int?;
        _observe(snapshot);
        return _sendContent(snapshot, generation, _version(_revision));
      }
      if (attempt < _maxAttempts) {
        await Future<void>.delayed(Duration(milliseconds: 60 * attempt));
      }
    }
    return false;
  }

  Future<void> _sendFiles(List<String> paths, int generation, ClipboardVersion version) async {
    bool isCurrent() => _active && generation == _generation && _channel.canSendFile;
    for (var attempt = 1; attempt <= _maxAttempts && isCurrent(); attempt++) {
      try {
        if (await _channel.sendClipboardFiles(paths, isCurrent, version)) return;
      } on ClipboardFileLimitExceeded {
        return;
      } on FileSystemException {
        // The file selection can change before the transfer starts.
      }
      if (attempt < _maxAttempts && isCurrent()) {
        await Future<void>.delayed(Duration(milliseconds: 150 * attempt));
      }
    }
  }

  ClipboardVersion _version(int? revision) {
    final version = _publishedVersion ??=
        ClipboardVersion(DateTime.now().millisecondsSinceEpoch, revision ?? 0);
    final intent = _copyIntent;
    if (intent != null && intent.$2 != revision &&
        (intent.$4 == null || intent.$4 == revision) &&
        _clock.elapsedMilliseconds <= intent.$3) {
      _copyIntent = (intent.$1, intent.$2, intent.$3, revision);
      return version.withRequest(intent.$1, controller: true);
    }
    return version;
  }

  Future<bool> _sendContent(Map<Object?, Object?> snapshot, int generation, ClipboardVersion version) async {
    final text = snapshot['text'];
    final html = snapshot['html'];
    final bmp = snapshot['bmp'];
    bool eligible() => _active && _channel.canSendClipboard;
    bool isCurrent() => eligible() && generation == _generation;
    if (html is! String && text is! String && bmp is! Uint8List) return false;

    Future<bool> send() {
      if (html is String && _channel.canSendClipboardHtml) {
        return _channel.sendClipboardHtml(
          text is String ? text : '',
          html,
          eligible,
          version,
        );
      }
      if (text is String) return _channel.sendClipboardText(text, eligible, version);
      if (bmp is Uint8List) return _channel.sendClipboardBmp(bmp, eligible, version);
      return Future.value(false);
    }

    for (var attempt = 1; attempt <= _maxAttempts && isCurrent(); attempt++) {
      final sent = await send();
      if (sent) return true;
      if (attempt < _maxAttempts && isCurrent()) {
        await Future<void>.delayed(Duration(milliseconds: 150 * attempt));
      }
    }
    if (isCurrent()) {
      developer.log('Clipboard sync stopped: peer did not confirm delivery',
          name: 'osmium.clipboard');
    }
    return false;
  }

  void dispose() {
    _timer?.cancel();
    _timer = null;
    if (_exchange?.source == this) _forgetExchange();
  }
}
