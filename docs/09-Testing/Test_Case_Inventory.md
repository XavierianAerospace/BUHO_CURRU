# Inventario de pruebas de robustez y rendimiento

Auditoría del 12 de diciembre de 2026. [Resultados y alcance por suite](Test_Results.md#22-auditoría-de-robustez-cobertura-y-rendimiento-2026-12-12).

## Inventario por caso y variante

Cada fila enlaza a la prueba que se ejecutó. Se muestran comprobaciones representativas del código. Las variantes parametrizadas comparten el cuerpo de la prueba y usan datos diferentes. Se excluyen las dos funciones de inicio y fin de QtTest.

<details>
<summary>tst_acquisition_thread (9)</summary>

| Caso | Resultado | Comprobaciones representativas |
|---|---|---|
| [`diagnosticsReturnsWithoutWaitingForTheWorker`](../../tests/cpp/tst_acquisition_thread.cpp#L160) | Aprobada | `QTRY_COMPARE(ready.count(), 1)`<br>`QCOMPARE(ready.first().first().toULongLong(), quint64(0))` |
| [`samplesArePublishedFromTheAcquisitionThread`](../../tests/cpp/tst_acquisition_thread.cpp#L189) | Aprobada | `QCOMPARE(emitter.load(), acquisition)`<br>`QTRY_COMPARE(published.samples.size(), size_t(1));` |
| [`guiStallDoesNotDelayAcquisition`](../../tests/cpp/tst_acquisition_thread.cpp#L216) | Aprobada | `QCOMPARE(ws.sessions().size(), 1)`<br>`QCOMPARE(readLines(ws.sessions().first().absoluteFilePath() + "/samples.csv").size(), total + 1)` |
| [`guiStallDelaysAcquisitionWithoutThread_control`](../../tests/cpp/tst_acquisition_thread.cpp#L246) | Aprobada | `QVERIFY(consecutiveFromOne(published.samples));`<br>`QVERIFY2(gap >= 400, qPrintable(QString("hueco de %1 ms").arg(gap)));` |
| [`burstOfLinesIsNotLost`](../../tests/cpp/tst_acquisition_thread.cpp#L271) | Aprobada | `QVERIFY(consecutiveFromOne(published.samples))`<br>`QCOMPARE(readLines(ws.sessions().first().absoluteFilePath() + "/samples.csv").size(), total + 1)` |
| [`resetArrivesAfterPendingSamples`](../../tests/cpp/tst_acquisition_thread.cpp#L293) | Aprobada | `QCOMPARE(ws.sessions().size(), 1)`<br>`QCOMPARE(readLines(ws.sessions().first().absoluteFilePath() + "/samples.csv").size(), 51)` |
| [`guiCommandsAndLinkStateWorkAcrossThreads`](../../tests/cpp/tst_acquisition_thread.cpp#L329) | Aprobada | `QTRY_COMPARE_WITH_TIMEOUT(manager.linkState(), int(SensorManager::Open), 4000)`<br>`QVERIFY(link.size() >= 3);` |
| [`shutdownJoinsTheThreadAndClosesTheSession`](../../tests/cpp/tst_acquisition_thread.cpp#L369) | Aprobada | `QCOMPARE(readLines(dir + "/samples.csv").size(), 4)`<br>`QCOMPARE(ws.sessions().size(), 1)` |
| [`oneHourReplayDoesNotFreezeTheInterface`](../../tests/cpp/tst_acquisition_thread.cpp#L402) | Aprobada | `QTRY_COMPARE_WITH_TIMEOUT(ui.received, qint64(36000), 60000)`<br>`QVERIFY2(ui.maxLatencyMs >= 1000, qPrintable(QString::number(ui.maxLatencyMs)))` |

</details>

<details>
<summary>tst_acquisition_worker (30)</summary>

| Caso | Resultado | Comprobaciones representativas |
|---|---|---|
| [`startOpensDefaultPortAndRetriesWithBackoff`](../../tests/cpp/tst_acquisition_worker.cpp#L99) | Aprobada | `QTRY_COMPARE_WITH_TIMEOUT(serialStartCalls().size(), 2, 3000)`<br>`QCOMPARE(worker.reconnectDelayMs(), 4000)` |
| [`startWithDeviceConnectedOpensThePort`](../../tests/cpp/tst_acquisition_worker.cpp#L121) | Aprobada | `QCOMPARE(states(link), (QList<int>{AcquisitionWorker::Opening, AcquisitionWorker::Open}))`<br>`QCOMPARE(int(worker.linkState()), int(AcquisitionWorker::Closed))` |
| [`lostDeviceIsReopenedAutomatically`](../../tests/cpp/tst_acquisition_worker.cpp#L136) | Aprobada | `QCOMPARE(serialStartCalls().size(), 3)`<br>`QCOMPARE(serialStartCalls().last().first, defaultPort())` |
| [`nonFatalOrLateErrorsDoNotReschedule`](../../tests/cpp/tst_acquisition_worker.cpp#L162) | Aprobada | `QCOMPARE(int(worker.linkState()), int(AcquisitionWorker::Closed))`<br>`QCOMPARE(serialStartCalls().size(), 1)` |
| [`shutdownStopsReconnecting`](../../tests/cpp/tst_acquisition_worker.cpp#L179) | Aprobada | `QCOMPARE(int(worker.linkState()), int(AcquisitionWorker::Closed))`<br>`QCOMPARE(serialStartCalls().size(), 1)` |
| [`setSerialReopensAndReportsTheResult`](../../tests/cpp/tst_acquisition_worker.cpp#L192) | Aprobada | `QTRY_COMPARE_WITH_TIMEOUT(serialStartCalls().size(), 3, 3000)`<br>`QCOMPARE(serialStartCalls().last(), (QPair<QString, int>("COM9", 9600)))` |
| [`overlongLineIsLoggedAndCounted`](../../tests/cpp/tst_acquisition_worker.cpp#L217) | Aprobada | `QCOMPARE(rawStatus(raw, 2), QString("ok"))`<br>`QCOMPARE(raw[2].split('\t').value(0), QString("2"));` |
| [`fullFrameIsLoggedPersistedAndPublished`](../../tests/cpp/tst_acquisition_worker.cpp#L240) | Aprobada | `QCOMPARE(column(rows, 1, "alt_rel_m"), QString("123.45"))`<br>`QCOMPARE(published.lines, QStringList{QString::fromLatin1(frame17())})` |
| [`frameWith15FieldsHasNoInventedPressure`](../../tests/cpp/tst_acquisition_worker.cpp#L274) | Aprobada | `QVERIFY(published.lines.value(0).endsWith(",123.45,,"))`<br>`QCOMPARE(column(samplesRows(worker), 1, "press_hpa"), QString())` |
| [`shortFrameIsLoggedButNotUsed`](../../tests/cpp/tst_acquisition_worker.cpp#L290) | Aprobada | `QCOMPARE(rawStatus(raw, 1), QString("incomplete"))`<br>`QCOMPARE(samplesRows(worker).size(), 1);` |
| [`corruptFieldIsRejectedNotZeroed`](../../tests/cpp/tst_acquisition_worker.cpp#L310) | Aprobada | `QVERIFY(published.lines.isEmpty())`<br>`QCOMPARE(rawStatus(rawLogRows(worker), 1), QString("parse_error"))` |
| [`impossibleLatitudeIsStoredFlaggedAndWithheld`](../../tests/cpp/tst_acquisition_worker.cpp#L328) | Aprobada | `QCOMPARE(column(rows, 1, "invalid"), QString("lat"))`<br>`QCOMPARE(readLines(ws.dataDir() + "/errores_sensores.csv").size(), 2)` |
| [`disabledReceptionStillKeepsRawBytes`](../../tests/cpp/tst_acquisition_worker.cpp#L351) | Aprobada | `QVERIFY(published.lines.isEmpty())`<br>`QCOMPARE(rawStatus(rawLogRows(worker), 1), QString("ignored"))` |
| [`clearDataPublishesNothingAndStartsANewSession`](../../tests/cpp/tst_acquisition_worker.cpp#L369) | Aprobada | `QCOMPARE(ws.sessions().size(), 2)`<br>`QCOMPARE(worker.getVectorData().back().seq, uint64_t(1))` |
| [`sessionHasManifestAndEvents`](../../tests/cpp/tst_acquisition_worker.cpp#L394) | Aprobada | `QCOMPARE(events[4].value("reason").toString(), QString("reset"))`<br>`QCOMPARE(closed.value("counts").toObject().value("events").toInt(), 5)` |
| [`shutdownClosesTheSessionAndSaysWhy`](../../tests/cpp/tst_acquisition_worker.cpp#L447) | Aprobada | `QCOMPARE(readJsonObject(dir + "/manifest.json").value("state").toString(), QString("closed"))`<br>`QCOMPARE(readJsonLines(dir + "/events.jsonl").last().value("reason").toString(), QString("shutdown"))` |
| [`replayResumesScanningAfterACorruptPrefix`](../../tests/cpp/tst_acquisition_worker.cpp#L460) | Aprobada | `QCOMPARE(replay.skippedLines(), 300)`<br>`QVERIFY(replay.error().isEmpty())` |
| [`replayReportsFailureWhenDeferredScanFindsNoValidRows`](../../tests/cpp/tst_acquisition_worker.cpp#L481) | Aprobada | `QCOMPARE(finished.count(), 0)`<br>`QVERIFY(worker.isReceivingEnabled())` |
| [`replayOfSessionKeepsPrecisionAndRestoresReception`](../../tests/cpp/tst_acquisition_worker.cpp#L507) | Aprobada | `QCOMPARE(worker.isReceivingEnabled(), true)`<br>`QCOMPARE(rx.last().first().toBool(), true)` |
| [`replayRestoresAPreviouslyDisabledReception`](../../tests/cpp/tst_acquisition_worker.cpp#L545) | Aprobada | `QVERIFY(worker.loadFromCsv(QStringLiteral(BUHO_FIXTURES_DIR "/legacy/raw_telemetry.csv")))`<br>`QCOMPARE(worker.isReceivingEnabled(), false)` |
| [`replayOfLegacyRawFileWorks`](../../tests/cpp/tst_acquisition_worker.cpp#L557) | Aprobada | `QCOMPARE(published.samples.back().seq, uint64_t(1888))`<br>`QVERIFY(published.samples[10].replayed)` |
| [`replayFollowsItsClockAndSpeed(1x: 1 s de datos)`](../../tests/cpp/tst_acquisition_worker.cpp#L584) | Aprobada | `QCOMPARE(published.samples.size(), size_t(11))`<br>`QCOMPARE(published.samples.back().rxMonoNs, int64_t(1000000000));` |
| [`replayFollowsItsClockAndSpeed(10x: 1 s de datos)`](../../tests/cpp/tst_acquisition_worker.cpp#L584) | Aprobada | `QCOMPARE(published.samples.size(), size_t(11))`<br>`QCOMPARE(published.samples.back().rxMonoNs, int64_t(1000000000));` |
| [`replayPauseStopsTheClock`](../../tests/cpp/tst_acquisition_worker.cpp#L609) | Aprobada | `QVERIFY2(published.samples.size() <= atPause + 3, qPrintable(QString::number(published.samples.size())))`<br>`QTRY_COMPARE_WITH_TIMEOUT(published.samples.size(), size_t(21), 5000)` |
| [`replayFlowControlWaitsForTheInterface`](../../tests/cpp/tst_acquisition_worker.cpp#L631) | Aprobada | `QTRY_COMPARE(batches.count(), 2)`<br>`QCOMPARE(published.samples.size(), size_t(2 * ReplaySource::kBatchRows))` |
| [`replayIsLoggedInTheSession`](../../tests/cpp/tst_acquisition_worker.cpp#L650) | Aprobada | `QVERIFY(finished.wait(5000))`<br>`QVERIFY2(types.contains("replay_started") && types.contains("replay_finished"), qPrintable(types.join(',')))` |
| [`historyIsBounded`](../../tests/cpp/tst_acquisition_worker.cpp#L671) | Aprobada | `QCOMPARE(history.front().seq, uint64_t(501))`<br>`QCOMPARE(history.back().seq, uint64_t(total))` |
| [`failedReplayKeepsReceptionEnabled`](../../tests/cpp/tst_acquisition_worker.cpp#L689) | Aprobada | `QCOMPARE(rx.count(), 0)`<br>`QVERIFY(!worker.lastError().isEmpty())` |
| [`receivingEnabledChangedIsEmittedOnlyOnChange`](../../tests/cpp/tst_acquisition_worker.cpp#L701) | Aprobada | `QCOMPARE(rx.count(), 1)` |
| [`perSampleCostIsWithinBudget`](../../tests/cpp/tst_acquisition_worker.cpp#L715) | Aprobada | `QVERIFY2(usPerSample < 200.0, qPrintable(QString("%1 us/muestra").arg(usPerSample)))`<br>`QCOMPARE(samplesRows(worker).size(), n + 2)` |

</details>

<details>
<summary>tst_app_services (24)</summary>

| Caso | Resultado | Comprobaciones representativas |
|---|---|---|
| [`recordingWorksWithoutAnyWindow`](../../tests/cpp/tst_app_services.cpp#L139) | Aprobada | `QCOMPARE(rows.size(), 4)`<br>`QCOMPARE(column(rows, 1, "lat"), QString("4.62834567"))` |
| [`sessionClockRunsWithoutAnyWindow`](../../tests/cpp/tst_app_services.cpp#L161) | Aprobada | `QCOMPARE(windows.sessionTimerTexto(), QString("00:00:00"))`<br>`QVERIFY(!windows.sessionClock()->isRunning())` |
| [`resetIsNotUndoneByQueuedSamples`](../../tests/cpp/tst_app_services.cpp#L184) | Aprobada | `QVERIFY(!windows.sessionClock()->isRunning())`<br>`QCOMPARE(windows.sessionTimerTexto(), QString("00:00:00"))` |
| [`serialDialogWorksWithoutAnyWindow`](../../tests/cpp/tst_app_services.cpp#L209) | Aprobada | `QCOMPARE(saved.value("serial").toObject().value("port").toString(), QString("COM7"))`<br>`QCOMPARE(saved.value("serial").toObject().value("baud").toInt(), 57600)` |
| [`windowManagerAppliesTheConfiguration`](../../tests/cpp/tst_app_services.cpp#L257) | Aprobada | `QCOMPARE(windows.sessionClock()->signalTimeoutMs(), 1000)`<br>`QTRY_VERIFY_WITH_TIMEOUT(windows.sessionClock()->isSignalLost(), 3000)` |
| [`replayDoesNotDriveTheClock`](../../tests/cpp/tst_app_services.cpp#L277) | Aprobada | `QVERIFY(done.wait(10000));`<br>`QVERIFY(!windows.sessionClock()->isRunning())` |
| [`replayFillsTheDashboardWithoutMixingLiveSamples`](../../tests/cpp/tst_app_services.cpp#L295) | Aprobada | `QCOMPARE(pointsOf(dashboard, "Roll"), 0)`<br>`QVERIFY(!speed->isVisible())` |
| [`dashboardShowsBusSamples`](../../tests/cpp/tst_app_services.cpp#L337) | Aprobada | `QVERIFY(hasLabelStartingWith(dashboard, "Paquete: ,-74.06412345,"))`<br>`QTRY_COMPARE(pointsOf(dashboard, "Roll"), 0)` |
| [`dashboardShowsTheSerialLinkState`](../../tests/cpp/tst_app_services.cpp#L371) | Aprobada | `QVERIFY(hasLabel(dashboard, " 115200"))`<br>`QTRY_VERIFY(hasLabel(dashboard, " " + port + " (reconectando)"))` |
| [`legacyViewerGetsTheRealTelemetryAddress`](../../tests/cpp/tst_app_services.cpp#L393) | Aprobada | `QCOMPARE(int(spec.restart), int(ProcessSupervisor::RestartPolicy::OnFailure))`<br>`QCOMPARE(spec.logFile, QString("D:/datos/logs/visor.log"))` |
| [`offlineMapGetsPortsTelemetryAndTiles`](../../tests/cpp/tst_app_services.cpp#L407) | Aprobada | `QCOMPARE(withoutTiles.environment.value("FRECCIA_FLASK_PORT"), QString("6001"))`<br>`QCOMPARE(withoutTiles.environment.value("FRECCIA_TILESERVER_PORT"), QString("6002"))` |
| [`viewerOpensWithItsMapServer`](../../tests/cpp/tst_app_services.cpp#L439) | Aprobada | `QCOMPARE(viewer.environment.value("BUHO_MAP_URL"), plan.mapUrl)`<br>`QVERIFY(!viewer.environment.contains("BUHO_MAP_PROBLEM"))` |
| [`viewerUsesARunningMapServerOrExplainsWhyThereIsNone`](../../tests/cpp/tst_app_services.cpp#L462) | Aprobada | `QCOMPARE(viewer.environment.value("BUHO_MAP_PROBLEM"), plan.mapProblem);`<br>`QVERIFY(!viewer.environment.contains("BUHO_MAP_URL"))` |
| [`sustainedInvalidFieldIsReportedOnce`](../../tests/cpp/tst_app_services.cpp#L487) | Aprobada | `QVERIFY2(quality().first().text.startsWith("Altura fuera del rango admitido (400000.0 m)"),`<br>`QVERIFY(quality().first().action.contains("mision_orbital"))` |
| [`mapTilesAreTakenFromTheDesktop`](../../tests/cpp/tst_app_services.cpp#L524) | Aprobada | `QCOMPARE(ExternalViewers::findMbtiles(config, desktop.path()), QString("E:/mapas/region.mbtiles"))`<br>`QCOMPARE(spec.environment.value("FRECCIA_MBTILES_PATH"), QString("E:/mapas/region.mbtiles"))` |
| [`viewersConnectToTheListeningAddress`](../../tests/cpp/tst_app_services.cpp#L555) | Aprobada | `QCOMPARE(ExternalViewers::clientHost("no-es-una-ip"), QString("127.0.0.1"))`<br>`QCOMPARE(ExternalViewers::clientHost("192.168.10.20"), QString("192.168.10.20"))` |
| [`viewersAreFoundFromTheConfiguration`](../../tests/cpp/tst_app_services.cpp#L564) | Aprobada | `QVERIFY(map.script.endsWith("PyWindow/main.py"))`<br>`QVERIFY(ExternalViewers::findOfflineMap(missing).problem.contains("map.python"))` |
| [`withoutShellViewsAreSeparateWindows`](../../tests/cpp/tst_app_services.cpp#L588) | Aprobada | `QVERIFY(dashboard && dashboard->isWindow() && dashboard->isVisible())`<br>`QCOMPARE(windows.widget(), dashboard.data());` |
| [`shellHostsTheViewsAndShowsTheState`](../../tests/cpp/tst_app_services.cpp#L610) | Aprobada | `QVERIFY2(shell.statusText().contains("visor: detenido"), qPrintable(shell.statusText()))`<br>`QTRY_VERIFY(shell.statusText().contains("reconectando"))` |
| [`startWindowHandsOverTheSelection`](../../tests/cpp/tst_app_services.cpp#L654) | Aprobada | `QVERIFY(!received[0].abrir3D)`<br>`QCOMPARE(received[0].visor, QFileInfo(existing).absoluteFilePath())` |
| [`qtStandardButtonsAreInSpanish`](../../tests/cpp/tst_app_services.cpp#L696) | Aprobada | `QCOMPARE(QCoreApplication::translate("QPlatformTheme", "Cancel"), QString("Cancelar"))`<br>`QVERIFY(UiLanguage::installQtSpanish(*QCoreApplication::instance(), {"D:/no/existe"}).isEmpty())` |
| [`chartOnlyPrefetchesHistoryDuringManualNavigation`](../../tests/cpp/tst_app_services.cpp#L716) | Aprobada | `QCOMPARE(panel.series()->count(), 2)`<br>`QCOMPARE(panel.series()->at(0), QPointF(20, 1))` |
| [`chartPanelPaintsTheThemeBackgroundFromTheStart`](../../tests/cpp/tst_app_services.cpp#L740) | Aprobada | `QCOMPARE(panel.chart()->backgroundBrush().color(), p.surface)`<br>`QCOMPARE(panel.chart()->axes(Qt::Horizontal).first()->titleBrush().color(), p.text)` |
| [`startWindowIsNeverSmallerThanItsContent`](../../tests/cpp/tst_app_services.cpp#L753) | Aprobada | `QVERIFY(QTest::qWaitForWindowExposed(&pequena))`<br>`QVERIFY2(pequena.width() >= need.width() && pequena.height() >= need.height(),` |

</details>

<details>
<summary>tst_appconfig (15)</summary>

| Caso | Resultado | Comprobaciones representativas |
|---|---|---|
| [`defaultsAreCompiledFromTheRepositoryFile`](../../tests/cpp/tst_appconfig.cpp#L115) | Aprobada | `QVERIFY(!file.isEmpty())`<br>`QCOMPARE(compiled, file)` |
| [`defaultValues`](../../tests/cpp/tst_appconfig.cpp#L125) | Aprobada | `QVERIFY(config.dataDir().isEmpty())`<br>`QCOMPARE(config.sourceOf("serial.baud"), QString("por defecto"))` |
| [`layersApplyInOrder`](../../tests/cpp/tst_appconfig.cpp#L146) | Aprobada | `QCOMPARE(config.sourceOf("session.signalTimeoutS"), QString("argumentos"))`<br>`QCOMPARE(withArgs.topicPort(), quint16(5004));` |
| [`orbitalMissionProfileLoads`](../../tests/cpp/tst_appconfig.cpp#L181) | Aprobada | `QCOMPARE(config.value("quality.fields.sats.range").toArray().at(1).toDouble(), 100.0)`<br>`QVERIFY(config.sourceOf("quality.fields.alt_rel_m.range").startsWith("perfil mision_orbital"))` |
| [`missingProfileIsReported`](../../tests/cpp/tst_appconfig.cpp#L197) | Aprobada | `QCOMPARE(warnings.size(), 1)`<br>`QVERIFY(warnings.first().contains("no-existe"))` |
| [`invalidValuesAreIgnoredWithAWarning`](../../tests/cpp/tst_appconfig.cpp#L211) | Aprobada | `QCOMPARE(config.videoPorts().size(), 4)`<br>`QVERIFY2(w.startsWith("prueba:") && w.contains("se ignora"), qPrintable(w))` |
| [`otherVersionIsIgnoredEntirely`](../../tests/cpp/tst_appconfig.cpp#L229) | Aprobada | `QVERIFY(warnings.first().contains("versión"))`<br>`QCOMPARE(config.serialBaud(), 115200)` |
| [`unreadableFilesAreReportedMissingOnesAreNot`](../../tests/cpp/tst_appconfig.cpp#L239) | Aprobada | `QVERIFY(!config.applyFile("usuario", tmp.filePath("lista.json"), &warnings))`<br>`QCOMPARE(warnings.size(), 2)` |
| [`environmentVariablesKeepWorking`](../../tests/cpp/tst_appconfig.cpp#L256) | Aprobada | `QCOMPARE(other.topicPort(), quint16(5000))`<br>`QCOMPARE(other.pressureCrit(), (std::pair<double, double>(700.0, 1300.0)))` |
| [`assignmentsParseJsonOrText`](../../tests/cpp/tst_appconfig.cpp#L291) | Aprobada | `QCOMPARE(warnings.size(), 3)`<br>`QCOMPARE(config.serialBaud(), 115200)` |
| [`savingKeepsTheRestOfTheUserFile`](../../tests/cpp/tst_appconfig.cpp#L309) | Aprobada | `QCOMPARE(next.serialBaud(), 57600)`<br>`QCOMPARE(warnings.size(), 1);` |
| [`savingRefusesInvalidValuesAndBrokenFiles`](../../tests/cpp/tst_appconfig.cpp#L340) | Aprobada | `QVERIFY(error.contains("no se sobrescribe"))`<br>`QCOMPARE(readFile(tmp.filePath("config.json")), QByteArray("{ esto no es JSON"))` |
| [`userConfigPathHonoursBuhoConfig`](../../tests/cpp/tst_appconfig.cpp#L357) | Aprobada | `QCOMPARE(AppConfig::userConfigPath(env), QDir::cleanPath(QDir::temp().filePath("buho/mi-config.json")))`<br>`QVERIFY(AppConfig::userConfigPath(emptyEnvironment()).endsWith("/config.json"))` |
| [`schemaAndDefaultsAgree`](../../tests/cpp/tst_appconfig.cpp#L366) | Aprobada | `QCOMPARE(required, schemaKeys)`<br>`QVERIFY2(item.isDouble(), qPrintable(where))` |
| [`codeEnforcesSchemaLimits`](../../tests/cpp/tst_appconfig.cpp#L423) | Aprobada | `QVERIFY2(!accepts(key, QJsonArray{good.at(0), good.at(0)}), qPrintable(key + ": acepta mín = máx"))`<br>`QVERIFY(checked > 30)` |

</details>

<details>
<summary>tst_dashboard_snapshot (1)</summary>

| Caso | Resultado | Comprobaciones representativas |
|---|---|---|
| [`dashboardBehaviourIsUnchanged`](../../tests/cpp/tst_dashboard_snapshot.cpp#L222) | Aprobada | `QVERIFY2(in.open(QIODevice::ReadOnly), "falta la referencia: grabar con BUHO_RECORD_SNAPSHOT=1")`<br>`QCOMPARE(actual, expected)` |

</details>

<details>
<summary>tst_dashboard_viewmodel (11)</summary>

| Caso | Resultado | Comprobaciones representativas |
|---|---|---|
| [`tenChartsInTheGridOrder`](../../tests/cpp/tst_dashboard_viewmodel.cpp#L45) | Aprobada | `QCOMPARE(specs[9].column, 1)`<br>`QCOMPARE(cells.size(), 10);` |
| [`validSampleProducesTextsAndAdvancesTime`](../../tests/cpp/tst_dashboard_viewmodel.cpp#L61) | Aprobada | `QVERIFY(first.packet.startsWith("Paquete: 4.62834567,-74.06412345,2001-02-03"))`<br>`QCOMPARE(find(second, "Roll")->t, 0.2)` |
| [`fiveSecondWindowShowsFiveSeconds`](../../tests/cpp/tst_dashboard_viewmodel.cpp#L84) | Aprobada | `QCOMPARE(range.second - range.first, 5.0)`<br>`QCOMPARE(visible, 26)` |
| [`timeNeverGoesBackwards`](../../tests/cpp/tst_dashboard_viewmodel.cpp#L100) | Aprobada | `QCOMPARE(find(model.onSample(sample(7)), "Roll")->t, 0.4)`<br>`QCOMPARE(find(model.onSample(earlier), "Roll")->t, 0.4)` |
| [`missingOrInvalidValuesAreNotPlotted`](../../tests/cpp/tst_dashboard_viewmodel.cpp#L110) | Aprobada | `QCOMPARE(u.servos[1], QString("—"))`<br>`QCOMPARE(u.gpsDate, QString("—"))` |
| [`alertLevelsComeFromTheRangeChecker`](../../tests/cpp/tst_dashboard_viewmodel.cpp#L127) | Aprobada | `QVERIFY(bogota.setPressureLimits(700, 800, 650, 850))`<br>`QCOMPARE(find(site.onSample(sample(0)), "Presión")->alertLevel, int(RangeChecker::OK))` |
| [`resetRestartsTimeAtZero`](../../tests/cpp/tst_dashboard_viewmodel.cpp#L147) | Aprobada | `QCOMPARE(find(model.onSample(sample(2)), "Roll")->t, 0.0)`<br>`QCOMPARE(find(model.onSample(sample(3)), "Roll")->t, 0.2)` |
| [`textsMatchTheView`](../../tests/cpp/tst_dashboard_viewmodel.cpp#L157) | Aprobada | `QCOMPARE(DashboardViewModel::servoText(0), QString("0°"));`<br>`QCOMPARE(DashboardViewModel::servoText(std::nan("")), QString("—"))` |
| [`timeWindow`](../../tests/cpp/tst_dashboard_viewmodel.cpp#L179) | Aprobada | `QCOMPARE(DashboardViewModel::xRange(9, 5), (std::pair<double, double>(4, 9)))`<br>`QCOMPARE(DashboardViewModel::xRange(3, 5), (std::pair<double, double>(0, 3)));` |
| [`yAxisGrowsButNeverShrinks`](../../tests/cpp/tst_dashboard_viewmodel.cpp#L194) | Aprobada | `QCOMPARE(DashboardViewModel::yRangeWith(0, 752, 100), (std::pair<double, double>(0, 752)))`<br>`QCOMPARE(DashboardViewModel::yRangeWith(-1, 1, -5), (std::pair<double, double>(-5, 1)))` |
| [`indicatorTexts`](../../tests/cpp/tst_dashboard_viewmodel.cpp#L202) | Aprobada | `QCOMPARE(DashboardViewModel::reconfiguredText("COM7", true), QString(" COM7"))`<br>`QCOMPARE(DashboardViewModel::reconfiguredText("COM9", false), QString(" COM9 (error)"))` |

</details>

<details>
<summary>tst_datacleaner (24)</summary>

| Caso | Resultado | Comprobaciones representativas |
|---|---|---|
| [`ascentAfterNoisyPadKeepsEveryValue`](../../tests/cpp/tst_datacleaner.cpp#L89) | Aprobada | `QVERIFY2(r.suspects <= 12, qPrintable(QString("marcadas: %1").arg(r.suspects)))`<br>`QVERIFY2(r.lastSuspectIndex <= 12, qPrintable(QString("última marcada: %1").arg(r.lastSuspectIndex)))` |
| [`ascentAfterConstantPadKeepsEveryValue`](../../tests/cpp/tst_datacleaner.cpp#L100) | Aprobada | `QCOMPARE(r.changed, 0)`<br>`QVERIFY2(r.lastSuspectIndex <= 12, qPrintable(QString("última marcada: %1").arg(r.lastSuspectIndex)))` |
| [`yawCrossingZeroIsNeitherFlaggedNorReplaced`](../../tests/cpp/tst_datacleaner.cpp#L110) | Aprobada | `QCOMPARE(out.Yaw, yaw)`<br>`QVERIFY2(!out.isSuspect(SensorField::Yaw), qPrintable(QString("muestra %1 (yaw %2) marcada").arg(i).arg(yaw)))` |
| [`servoLimitsAreValid`](../../tests/cpp/tst_datacleaner.cpp#L127) | Aprobada | `QCOMPARE(out.Servo2, 180.0f)`<br>`QCOMPARE(out.invalidMask, 0u)` |
| [`impossibleValueIsKeptAndFlagged(latitud 95)`](../../tests/cpp/tst_datacleaner.cpp#L159) | Aprobada | `QVERIFY(std::isnan(out.numeric(f)));`<br>`QVERIFY(std::fabs(stored.numeric(f) - input) < 1e-3)` |
| [`impossibleValueIsKeptAndFlagged(latitud -95)`](../../tests/cpp/tst_datacleaner.cpp#L159) | Aprobada | `QVERIFY(std::isnan(out.numeric(f)));`<br>`QVERIFY(std::fabs(stored.numeric(f) - input) < 1e-3)` |
| [`impossibleValueIsKeptAndFlagged(longitud 200)`](../../tests/cpp/tst_datacleaner.cpp#L159) | Aprobada | `QVERIFY(std::isnan(out.numeric(f)));`<br>`QVERIFY(std::fabs(stored.numeric(f) - input) < 1e-3)` |
| [`impossibleValueIsKeptAndFlagged(satélites 150)`](../../tests/cpp/tst_datacleaner.cpp#L159) | Aprobada | `QVERIFY(std::isnan(out.numeric(f)));`<br>`QVERIFY(std::fabs(stored.numeric(f) - input) < 1e-3)` |
| [`impossibleValueIsKeptAndFlagged(HDOP 0)`](../../tests/cpp/tst_datacleaner.cpp#L159) | Aprobada | `QVERIFY(std::isnan(out.numeric(f)));`<br>`QVERIFY(std::fabs(stored.numeric(f) - input) < 1e-3)` |
| [`impossibleValueIsKeptAndFlagged(roll 400)`](../../tests/cpp/tst_datacleaner.cpp#L159) | Aprobada | `QVERIFY(std::isnan(out.numeric(f)));`<br>`QVERIFY(std::fabs(stored.numeric(f) - input) < 1e-3)` |
| [`impossibleValueIsKeptAndFlagged(yaw 400)`](../../tests/cpp/tst_datacleaner.cpp#L159) | Aprobada | `QVERIFY(std::isnan(out.numeric(f)));`<br>`QVERIFY(std::fabs(stored.numeric(f) - input) < 1e-3)` |
| [`impossibleValueIsKeptAndFlagged(AltDiff 60000)`](../../tests/cpp/tst_datacleaner.cpp#L159) | Aprobada | `QVERIFY(std::isnan(out.numeric(f)));`<br>`QVERIFY(std::fabs(stored.numeric(f) - input) < 1e-3)` |
| [`impossibleValueIsKeptAndFlagged(servo 200)`](../../tests/cpp/tst_datacleaner.cpp#L159) | Aprobada | `QVERIFY(std::isnan(out.numeric(f)));`<br>`QVERIFY(std::fabs(stored.numeric(f) - input) < 1e-3)` |
| [`impossibleValueIsKeptAndFlagged(servo -5)`](../../tests/cpp/tst_datacleaner.cpp#L159) | Aprobada | `QVERIFY(std::isnan(out.numeric(f)));`<br>`QVERIFY(std::fabs(stored.numeric(f) - input) < 1e-3)` |
| [`impossibleValueIsKeptAndFlagged(presión 0)`](../../tests/cpp/tst_datacleaner.cpp#L159) | Aprobada | `QVERIFY(std::isnan(out.numeric(f)));`<br>`QVERIFY(std::fabs(stored.numeric(f) - input) < 1e-3)` |
| [`impossibleValueIsKeptAndFlagged(presión 2500)`](../../tests/cpp/tst_datacleaner.cpp#L159) | Aprobada | `QVERIFY(std::isnan(out.numeric(f)));`<br>`QVERIFY(std::fabs(stored.numeric(f) - input) < 1e-3)` |
| [`impossibleValueIsKeptAndFlagged(temperatura -60)`](../../tests/cpp/tst_datacleaner.cpp#L159) | Aprobada | `QVERIFY(std::isnan(out.numeric(f)));`<br>`QVERIFY(std::fabs(stored.numeric(f) - input) < 1e-3)` |
| [`impossibleValueIsKeptAndFlagged(temperatura 90)`](../../tests/cpp/tst_datacleaner.cpp#L159) | Aprobada | `QVERIFY(std::isnan(out.numeric(f)));`<br>`QVERIFY(std::fabs(stored.numeric(f) - input) < 1e-3)` |
| [`noFixValuesAreValidButLogged`](../../tests/cpp/tst_datacleaner.cpp#L178) | Aprobada | `QCOMPARE(out.hdop, 25.0f)`<br>`QCOMPARE(QString::fromStdString(detail), QString::fromUtf8("Satélites HDOP "))` |
| [`absentFieldIsNeitherInvalidNorInvented`](../../tests/cpp/tst_datacleaner.cpp#L193) | Aprobada | `QCOMPARE(out.invalidMask, 0u)`<br>`QVERIFY(std::isnan(out.pressure))` |
| [`errorDetailKeepsLegacyRules`](../../tests/cpp/tst_datacleaner.cpp#L204) | Aprobada | `QCOMPARE(QString::fromStdString(detail), QString::fromUtf8("Latitud Longitud Satélites HDOP "))`<br>`QVERIFY(detail.empty())` |
| [`spikeIsFlaggedButKept`](../../tests/cpp/tst_datacleaner.cpp#L222) | Aprobada | `QCOMPARE(out.AltDiff, 100.0f)`<br>`QVERIFY(!(assessOne(cleaner, next).spikeMask & fieldBit(SensorField::AltDiff)))` |
| [`resetDiscardsStatisticalHistory`](../../tests/cpp/tst_datacleaner.cpp#L242) | Aprobada | `QVERIFY(assessOne(cleaner, jump).isSuspect(SensorField::AltDiff))`<br>`QVERIFY(!assessOne(cleaner, jump).isSuspect(SensorField::AltDiff))` |
| [`invalidValuesDoNotEnterHistory`](../../tests/cpp/tst_datacleaner.cpp#L258) | Aprobada | `QVERIFY(!assessOne(cleaner, sample(21)).isSuspect(SensorField::Latitude))` |

</details>

<details>
<summary>tst_datatopic (9)</summary>

| Caso | Resultado | Comprobaciones representativas |
|---|---|---|
| [`listensOnlyOnLoopbackByDefault`](../../tests/cpp/tst_datatopic.cpp#L58) | Aprobada | `QCOMPARE(m_topic->serverAddress(), QHostAddress(QHostAddress::LocalHost))`<br>`QVERIFY(m_topic->serverPort() > 0)` |
| [`busSamplesReachClientsAsLines`](../../tests/cpp/tst_datatopic.cpp#L65) | Aprobada | `QCOMPARE(received, expected)`<br>`QTRY_COMPARE(m_topic->clientCount(), 0)` |
| [`clientLimitIsEnforced`](../../tests/cpp/tst_datatopic.cpp#L84) | Aprobada | `QCOMPARE(m_topic->clientCount(), DataTopic::kMaxClients)`<br>`QTRY_COMPARE(m_topic->clientCount(), 0)` |
| [`slowClientDoesNotGrowMemoryWithoutBound`](../../tests/cpp/tst_datatopic.cpp#L102) | Aprobada | `QVERIFY2(m_topic->droppedMessages() > droppedBefore, "se esperaba descartar mensajes del cliente lento")`<br>`QTRY_COMPARE(m_topic->clientCount(), 0)` |
| [`bindAddressComesFromTheEnvironment`](../../tests/cpp/tst_datatopic.cpp#L117) | Aprobada | `QCOMPARE(DataTopic::configuredAddress(), QHostAddress(QHostAddress::LocalHost))`<br>`QCOMPARE(DataTopic::configuredAddress(), QHostAddress(QHostAddress::LocalHost))` |
| [`portComesFromTheEnvironment`](../../tests/cpp/tst_datatopic.cpp#L127) | Aprobada | `QCOMPARE(DataTopic::configuredPort(), quint16(5000))`<br>`QCOMPARE(DataTopic::configuredPort(), quint16(5000))` |
| [`addressAndPortFromTheConfiguration`](../../tests/cpp/tst_datatopic.cpp#L140) | Aprobada | `QVERIFY(loopback.isListening())`<br>`QCOMPARE(loopback.serverAddress(), QHostAddress(QHostAddress::LocalHost))` |
| [`jsonV1ContractOverTcp`](../../tests/cpp/tst_datatopic.cpp#L155) | Aprobada | `QCOMPARE(restarted.value("type").toString(), QString("session_started"))`<br>`QVERIFY(restarted.value("session").toString() != session)` |
| [`jsonV1UsesTheSessionIdOnDisk`](../../tests/cpp/tst_datatopic.cpp#L210) | Aprobada | `QCOMPARE(nextSession(), QString("disco-1"))`<br>`QCOMPARE(nextSession(), QString("disco-2"))` |

</details>

<details>
<summary>tst_deployment_check (3)</summary>

| Caso | Resultado | Comprobaciones representativas |
|---|---|---|
| [`buildTreePasses`](../../tests/cpp/tst_deployment_check.cpp#L29) | Aprobada | `QVERIFY(text.contains("Resultado: correcto"))`<br>`QVERIFY(text.contains(QCoreApplication::applicationVersion()))` |
| [`failuresAndWarnings`](../../tests/cpp/tst_deployment_check.cpp#L49) | Aprobada | `QVERIFY(text.contains("[FALLO] C: z"))`<br>`QVERIFY(text.contains("Resultado: FALLO"))` |
| [`reportIsWritten`](../../tests/cpp/tst_deployment_check.cpp#L62) | Aprobada | `QVERIFY(readLines(path).contains("[OK] A: x"))`<br>`QVERIFY(!DeploymentCheck::writeReport({}, ws.path("no/existe/informe.txt")))` |

</details>

<details>
<summary>tst_gui_frametime (5)</summary>

| Caso | Resultado | Comprobaciones representativas |
|---|---|---|
| [`dashboardFrameTimeAt50Hz`](../../tests/cpp/tst_gui_frametime.cpp#L101) | Aprobada en ejecución adicional | `QVERIFY(reader)`<br>`QVERIFY(frames.size() > 100)` |
| [`dashboardCostVsSessionLength(Max)`](../../tests/cpp/tst_gui_frametime.cpp#L177) | Aprobada en ejecución adicional | `QVERIFY(ws.isValid())` |
| [`dashboardCostVsSessionLength(60 s)`](../../tests/cpp/tst_gui_frametime.cpp#L177) | Aprobada en ejecución adicional | `QVERIFY(ws.isValid())` |
| [`endToEndLatencyAt50Hz`](../../tests/cpp/tst_gui_frametime.cpp#L254) | Aprobada en ejecución adicional | `QVERIFY(reader)`<br>`QVERIFY(latency.size() > 100)` |
| [`soakAt50Hz`](../../tests/cpp/tst_gui_frametime.cpp#L339) | Aprobada en ejecución adicional | `QVERIFY(reader)`<br>`QTRY_COMPARE_WITH_TIMEOUT(qint64(dashboard.panels().first()->buffer().appended()), sentTotal, 5000)` |

</details>

<details>
<summary>tst_lineframer (7)</summary>

| Caso | Resultado | Comprobaciones representativas |
|---|---|---|
| [`splitsCompleteLinesAndKeepsTerminators`](../../tests/cpp/tst_lineframer.cpp#L15) | Aprobada | `QVERIFY(r.overlong.isEmpty())`<br>`QCOMPARE(f.pendingBytes(), 0)` |
| [`partialLineWaitsForItsNewline`](../../tests/cpp/tst_lineframer.cpp#L24) | Aprobada | `QCOMPARE(f.feed("4567,-74\n").lines, (QList<QByteArray>{"4.62834567,-74\n"}))`<br>`QCOMPARE(f.pendingBytes(), 0)` |
| [`lineOfExactlyTheLimitIsAccepted`](../../tests/cpp/tst_lineframer.cpp#L33) | Aprobada | `QCOMPARE(f.feed(line).lines, (QList<QByteArray>{line}))`<br>`QCOMPARE(f.discardedLines(), quint64(0))` |
| [`overlongLineIsDiscardedAndReported`](../../tests/cpp/tst_lineframer.cpp#L41) | Aprobada | `QCOMPARE(r.overlong.first(), QByteArray(LineFramer::kMaxLineBytes, 'z'))`<br>`QCOMPARE(f.discardedLines(), quint64(1))` |
| [`unterminatedFloodKeepsMemoryBounded`](../../tests/cpp/tst_lineframer.cpp#L53) | Aprobada | `QCOMPARE(f.discardedLines(), quint64(1))`<br>`QCOMPARE(r.lines, (QList<QByteArray>{"valida\n"}))` |
| [`overlongLineInChunksIsCountedOnce`](../../tests/cpp/tst_lineframer.cpp#L72) | Aprobada | `QCOMPARE(f.feed("q\nok\n").lines, (QList<QByteArray>{"ok\n"}))`<br>`QCOMPARE(f.discardedLines(), quint64(1))` |
| [`resetDropsThePartialLine`](../../tests/cpp/tst_lineframer.cpp#L82) | Aprobada | `QCOMPARE(f.pendingBytes(), 0)`<br>`QCOMPARE(f.feed("nueva\n").lines, (QList<QByteArray>{"nueva\n"}))` |

</details>

<details>
<summary>tst_logging (2)</summary>

| Caso | Resultado | Comprobaciones representativas |
|---|---|---|
| [`rotationKeepsTheNewestFiles`](../../tests/cpp/tst_logging.cpp#L34) | Aprobada | `QCOMPARE(readAll(log + ".3"), QByteArray(11, 'c'))`<br>`QVERIFY(!QFile::exists(log + ".4"))` |
| [`applicationMessagesGoToTheFile`](../../tests/cpp/tst_logging.cpp#L54) | Aprobada | `QVERIFY(!readAll(path).contains("después"))`<br>`QCOMPARE(previousCalls, 24)` |

</details>

<details>
<summary>tst_main_shell (31)</summary>

| Caso | Resultado | Comprobaciones representativas |
|---|---|---|
| [`equivalenceTableIsCovered(Grabar / Detener)`](../../tests/cpp/tst_main_shell.cpp#L141) | Aprobada | `QVERIFY2(!menuOf(a, *rig.shell).isEmpty(), qPrintable(control + ": no está en la barra de menús"));`<br>`QCOMPARE(a->shortcut().toString(), shortcut)` |
| [`equivalenceTableIsCovered(Ver antiguos)`](../../tests/cpp/tst_main_shell.cpp#L141) | Aprobada | `QVERIFY2(!menuOf(a, *rig.shell).isEmpty(), qPrintable(control + ": no está en la barra de menús"));`<br>`QCOMPARE(a->shortcut().toString(), shortcut)` |
| [`equivalenceTableIsCovered(Recibir / No recibir)`](../../tests/cpp/tst_main_shell.cpp#L141) | Aprobada | `QVERIFY2(!menuOf(a, *rig.shell).isEmpty(), qPrintable(control + ": no está en la barra de menús"));`<br>`QCOMPARE(a->shortcut().toString(), shortcut)` |
| [`equivalenceTableIsCovered(Reiniciar)`](../../tests/cpp/tst_main_shell.cpp#L141) | Aprobada | `QVERIFY2(!menuOf(a, *rig.shell).isEmpty(), qPrintable(control + ": no está en la barra de menús"));`<br>`QCOMPARE(a->shortcut().toString(), shortcut)` |
| [`equivalenceTableIsCovered(Pantalla 2D)`](../../tests/cpp/tst_main_shell.cpp#L141) | Aprobada | `QVERIFY2(!menuOf(a, *rig.shell).isEmpty(), qPrintable(control + ": no está en la barra de menús"));`<br>`QCOMPARE(a->shortcut().toString(), shortcut)` |
| [`equivalenceTableIsCovered(Pantalla 3D)`](../../tests/cpp/tst_main_shell.cpp#L141) | Aprobada | `QVERIFY2(!menuOf(a, *rig.shell).isEmpty(), qPrintable(control + ": no está en la barra de menús"));`<br>`QCOMPARE(a->shortcut().toString(), shortcut)` |
| [`equivalenceTableIsCovered(Configurar COM y Baud)`](../../tests/cpp/tst_main_shell.cpp#L141) | Aprobada | `QVERIFY2(!menuOf(a, *rig.shell).isEmpty(), qPrintable(control + ": no está en la barra de menús"));`<br>`QCOMPARE(a->shortcut().toString(), shortcut)` |
| [`equivalenceTableIsCovered(Close the program)`](../../tests/cpp/tst_main_shell.cpp#L141) | Aprobada | `QVERIFY2(!menuOf(a, *rig.shell).isEmpty(), qPrintable(control + ": no está en la barra de menús"));`<br>`QCOMPARE(a->shortcut().toString(), shortcut)` |
| [`equivalenceTableIsCovered(Actitud (visor Python))`](../../tests/cpp/tst_main_shell.cpp#L141) | Aprobada | `QVERIFY2(!menuOf(a, *rig.shell).isEmpty(), qPrintable(control + ": no está en la barra de menús"));`<br>`QCOMPARE(a->shortcut().toString(), shortcut)` |
| [`equivalenceTableIsCovered(Visores y mapa)`](../../tests/cpp/tst_main_shell.cpp#L141) | Aprobada | `QVERIFY2(!menuOf(a, *rig.shell).isEmpty(), qPrintable(control + ": no está en la barra de menús"));`<br>`QCOMPARE(a->shortcut().toString(), shortcut)` |
| [`equivalenceTableIsCovered(Sesiones)`](../../tests/cpp/tst_main_shell.cpp#L141) | Aprobada | `QVERIFY2(!menuOf(a, *rig.shell).isEmpty(), qPrintable(control + ": no está en la barra de menús"));`<br>`QCOMPARE(a->shortcut().toString(), shortcut)` |
| [`equivalenceTableIsCovered(Configuración)`](../../tests/cpp/tst_main_shell.cpp#L141) | Aprobada | `QVERIFY2(!menuOf(a, *rig.shell).isEmpty(), qPrintable(control + ": no está en la barra de menús"));`<br>`QCOMPARE(a->shortcut().toString(), shortcut)` |
| [`equivalenceTableIsCovered(Diagnóstico)`](../../tests/cpp/tst_main_shell.cpp#L141) | Aprobada | `QVERIFY2(!menuOf(a, *rig.shell).isEmpty(), qPrintable(control + ": no está en la barra de menús"));`<br>`QCOMPARE(a->shortcut().toString(), shortcut)` |
| [`equivalenceTableIsCovered(Pantalla completa)`](../../tests/cpp/tst_main_shell.cpp#L141) | Aprobada | `QVERIFY2(!menuOf(a, *rig.shell).isEmpty(), qPrintable(control + ": no está en la barra de menús"));`<br>`QCOMPARE(a->shortcut().toString(), shortcut)` |
| [`oneClickControls`](../../tests/cpp/tst_main_shell.cpp#L154) | Aprobada | `QVERIFY(rig.shell->statusText().contains("Rx en pausa"))`<br>`QVERIFY(rig.windows.isReceivingEnabled())` |
| [`operationModuleKeepsTheDashboardControls`](../../tests/cpp/tst_main_shell.cpp#L187) | Aprobada | `QVERIFY(chart->autoFollow())`<br>`QVERIFY(!chart->autoFollow())` |
| [`shortcutsAreUniqueAndCalibrationIsOptIn`](../../tests/cpp/tst_main_shell.cpp#L214) | Aprobada | `QVERIFY(withCalibration.action("Calibrar acelerómetro"))`<br>`QVERIFY(withCalibration.action("Calibrar giroscopio"))` |
| [`statusBarAndHeaderShowRealState`](../../tests/cpp/tst_main_shell.cpp#L235) | Aprobada | `QTRY_VERIFY(rig.shell->statusText().contains("reconectando"))`<br>`QVERIFY(rig.windows.notifications()->mostRelevant().source == "Puerto serie")` |
| [`closingWhileRecordingAsks`](../../tests/cpp/tst_main_shell.cpp#L266) | Aprobada | `QVERIFY(!AppCommands::quit(rig.shell.get(), &rig.windows));`<br>`QVERIFY(!AppCommands::newSession(nullptr, &rig.windows) &#124;&#124; true)` |
| [`newSessionNeedsConfirmation`](../../tests/cpp/tst_main_shell.cpp#L281) | Aprobada | `QVERIFY(AppCommands::newSession(nullptr, &rig.windows))`<br>`QCOMPARE(readJsonObject(first + "/manifest.json").value("state").toString(), QString("closed"))` |
| [`sessionsModule`](../../tests/cpp/tst_main_shell.cpp#L296) | Aprobada | `QVERIFY(rig.windows.modoArchivo())`<br>`QCOMPARE(rig.windows.archivoActual(), QString("samples.csv"))` |
| [`sessionsModuleRecoversInterruptedSessions`](../../tests/cpp/tst_main_shell.cpp#L323) | Aprobada | `QCOMPARE(sessions->rowCount(), 3);`<br>`QVERIFY(marked)` |
| [`failedReplayIsNotified`](../../tests/cpp/tst_main_shell.cpp#L367) | Aprobada | `QVERIFY(!rig.windows.modoArchivo())`<br>`QCOMPARE(rig.windows.notifications()->mostRelevant().source, QString("Reproducción"))` |
| [`settingsModule`](../../tests/cpp/tst_main_shell.cpp#L376) | Aprobada | `QCOMPARE(serialStartCalls().last(), (QPair<QString, int>("COM9", 115200)))`<br>`QCOMPARE(readJsonObject(rig.ws.configFile()).value("serial").toObject().value("port").toString(), QString("COM9"))` |
| [`diagnosticsModule`](../../tests/cpp/tst_main_shell.cpp#L402) | Aprobada | `QTRY_COMPARE(diag->processRows(), 1)`<br>`QTRY_VERIFY_WITH_TIMEOUT(rig.processes.state("visor") == ProcessSupervisor::Stopped, 10000)` |
| [`viewersModule`](../../tests/cpp/tst_main_shell.cpp#L425) | Aprobada | `QTRY_VERIFY_WITH_TIMEOUT(rig.shell->statusText().contains("visor: "), 5000)`<br>`QTRY_VERIFY_WITH_TIMEOUT(viewers->stateText("visor").contains("detenido"), 10000)` |
| [`attitudeHorizonConvention`](../../tests/cpp/tst_main_shell.cpp#L452) | Aprobada | `QVERIFY(qAbs(right.x() - (100 + 50 * std::cos(qDegreesToRadians(30.0)))) < 1e-9)`<br>`QVERIFY(qAbs(right.y() - (100 - 50 * std::sin(qDegreesToRadians(30.0)))) < 1e-9)` |
| [`attitudeModule`](../../tests/cpp/tst_main_shell.cpp#L468) | Aprobada | `QCOMPARE(view->indicator()->roll(), 1.5)`<br>`QTRY_COMPARE(view->valuesText(), QString::fromUtf8("roll — &#124; pitch — &#124; yaw —"))` |
| [`fitsCommonLogicalScreens`](../../tests/cpp/tst_main_shell.cpp#L491) | Aprobada | `QVERIFY2(min.width() <= 1280 && min.height() <= 720, qPrintable(QString("%1x%2").arg(min.width()).arg(min.height())))` |
| [`modulesStayAccessibleOnACompactScreen`](../../tests/cpp/tst_main_shell.cpp#L508) | Aprobada | `QVERIFY(page && page->isVisible())`<br>`QVERIFY(rig.shell->navButton(module)->isVisible())` |
| [`classicDashboardFitsASmallLaptopScreen`](../../tests/cpp/tst_main_shell.cpp#L528) | Aprobada | `QVERIFY(scroll->widget()->size().expandedTo(scroll->widget()->minimumSizeHint()) == scroll->widget()->size())`<br>`QTRY_VERIFY(scroll->widget()->geometry().bottom() < scroll->viewport()->height())` |

</details>

<details>
<summary>tst_offline_map_smoke (1)</summary>

| Caso | Resultado | Comprobaciones representativas |
|---|---|---|
| [`headlessMapAnswersAndItsWholeTreeStops`](../../tests/cpp/tst_offline_map_smoke.cpp#L110) | Aprobada en ejecución adicional | `QVERIFY(!portOpen(flask))`<br>`QVERIFY(!portOpen(tiles))` |

</details>

<details>
<summary>tst_parser (25)</summary>

| Caso | Resultado | Comprobaciones representativas |
|---|---|---|
| [`fullFrameIsParsedExactly`](../../tests/cpp/tst_parser.cpp#L18) | Aprobada | `QCOMPARE(s.pressure, 752.0f)`<br>`QCOMPARE(s.temperature, 18.0f)` |
| [`frameWith15FieldsHasNoPressure`](../../tests/cpp/tst_parser.cpp#L36) | Aprobada | `QVERIFY(std::isnan(s.temperature))`<br>`QCOMPARE(s.AltDiff, 123.45f)` |
| [`frameWith16FieldsIgnoresTheExtraOne`](../../tests/cpp/tst_parser.cpp#L46) | Aprobada | `QCOMPARE(parseTelemetryLine(firstFields(frame17(), 16), s).status, ParseStatus::Ok)`<br>`QVERIFY(std::isnan(s.pressure))` |
| [`extraFieldsAreIgnored`](../../tests/cpp/tst_parser.cpp#L53) | Aprobada | `QCOMPARE(parseTelemetryLine(frame17() + ",99,98", s).status, ParseStatus::Ok)`<br>`QCOMPARE(s.temperature, 18.0f)` |
| [`blankOptionalFieldsAreAbsent`](../../tests/cpp/tst_parser.cpp#L61) | Aprobada | `QCOMPARE(parseTelemetryLine(line, s).status, ParseStatus::Ok)`<br>`QVERIFY(std::isnan(s.pressure) && std::isnan(s.temperature))` |
| [`unreadableFieldRejectsTheLine(latitud 4.6X83)`](../../tests/cpp/tst_parser.cpp#L85) | Aprobada | `QCOMPARE(r.badField, field)`<br>`QCOMPARE(s.latitude, before.latitude);` |
| [`unreadableFieldRejectsTheLine(longitud vacía)`](../../tests/cpp/tst_parser.cpp#L85) | Aprobada | `QCOMPARE(r.badField, field)`<br>`QCOMPARE(s.latitude, before.latitude);` |
| [`unreadableFieldRejectsTheLine(segundos abc)`](../../tests/cpp/tst_parser.cpp#L85) | Aprobada | `QCOMPARE(r.badField, field)`<br>`QCOMPARE(s.latitude, before.latitude);` |
| [`unreadableFieldRejectsTheLine(satélites 9.5)`](../../tests/cpp/tst_parser.cpp#L85) | Aprobada | `QCOMPARE(r.badField, field)`<br>`QCOMPARE(s.latitude, before.latitude);` |
| [`unreadableFieldRejectsTheLine(roll nan)`](../../tests/cpp/tst_parser.cpp#L85) | Aprobada | `QCOMPARE(r.badField, field)`<br>`QCOMPARE(s.latitude, before.latitude);` |
| [`unreadableFieldRejectsTheLine(yaw inf)`](../../tests/cpp/tst_parser.cpp#L85) | Aprobada | `QCOMPARE(r.badField, field)`<br>`QCOMPARE(s.latitude, before.latitude);` |
| [`unreadableFieldRejectsTheLine(servo 1e999)`](../../tests/cpp/tst_parser.cpp#L85) | Aprobada | `QCOMPARE(r.badField, field)`<br>`QCOMPARE(s.latitude, before.latitude);` |
| [`unreadableFieldRejectsTheLine(AltDiff 12..3)`](../../tests/cpp/tst_parser.cpp#L85) | Aprobada | `QCOMPARE(r.badField, field)`<br>`QCOMPARE(s.latitude, before.latitude);` |
| [`unreadableFieldRejectsTheLine(presión 7x2)`](../../tests/cpp/tst_parser.cpp#L85) | Aprobada | `QCOMPARE(r.badField, field)`<br>`QCOMPARE(s.latitude, before.latitude);` |
| [`unreadableFieldRejectsTheLine(temperatura --)`](../../tests/cpp/tst_parser.cpp#L85) | Aprobada | `QCOMPARE(r.badField, field)`<br>`QCOMPARE(s.latitude, before.latitude);` |
| [`satellitesAsDecimalIntegerAreAccepted`](../../tests/cpp/tst_parser.cpp#L99) | Aprobada | `QCOMPARE(parseTelemetryLine(fields.join(','), s).status, ParseStatus::Ok)`<br>`QCOMPARE(s.satellites, 9)` |
| [`emptyAndShortLinesAreClassified(vacía)`](../../tests/cpp/tst_parser.cpp#L117) | Aprobada | `QCOMPARE(parseTelemetryLine(line, s).status, expected)` |
| [`emptyAndShortLinesAreClassified(solo CRLF)`](../../tests/cpp/tst_parser.cpp#L117) | Aprobada | `QCOMPARE(parseTelemetryLine(line, s).status, expected)` |
| [`emptyAndShortLinesAreClassified(3 campos)`](../../tests/cpp/tst_parser.cpp#L117) | Aprobada | `QCOMPARE(parseTelemetryLine(line, s).status, expected)` |
| [`emptyAndShortLinesAreClassified(14 campos)`](../../tests/cpp/tst_parser.cpp#L117) | Aprobada | `QCOMPARE(parseTelemetryLine(line, s).status, expected)` |
| [`spacesAroundFieldsAreTolerated`](../../tests/cpp/tst_parser.cpp#L125) | Aprobada | `QCOMPARE(s.latitude, 4.62834567)`<br>`QCOMPARE(QString::fromStdString(s.date), QString("2001-02-03"))` |
| [`receptionMetadataIsNotTouched`](../../tests/cpp/tst_parser.cpp#L138) | Aprobada | `QCOMPARE(s.rxUtcMs, int64_t(1234))`<br>`QCOMPARE(s.rxMonoNs, int64_t(5678))` |
| [`senderPrefixIsStripped(#ID:)`](../../tests/cpp/tst_parser.cpp#L158) | Aprobada | `QCOMPARE(s.latitude, 4.62834567)`<br>`QCOMPARE(QString::fromStdString(s.utc_time), QString("04:05:06.000"));` |
| [`senderPrefixIsStripped(BUHO: con espacio)`](../../tests/cpp/tst_parser.cpp#L158) | Aprobada | `QCOMPARE(s.latitude, 4.62834567)`<br>`QCOMPARE(QString::fromStdString(s.utc_time), QString("04:05:06.000"));` |
| [`statusNamesMatchRawLog`](../../tests/cpp/tst_parser.cpp#L167) | Aprobada | `QCOMPARE(QString(parseStatusName(ParseStatus::Incomplete)), QString("incomplete"))`<br>`QCOMPARE(QString(parseStatusName(ParseStatus::ParseError)), QString("parse_error"))` |

</details>

<details>
<summary>tst_persistence (21)</summary>

| Caso | Resultado | Comprobaciones representativas |
|---|---|---|
| [`oversizedCsvRowIsDiscardedWithoutAcceptingItsTail`](../../tests/cpp/tst_persistence.cpp#L32) | Aprobada | `QVERIFY(!reader.next(data))`<br>`QCOMPARE(reader.skippedLines(), 1)` |
| [`sessionFolderLayout`](../../tests/cpp/tst_persistence.cpp#L56) | Aprobada | `QCOMPARE(readLines(w.rawLogPath()), QStringList{QString::fromLatin1(TelemetryCsv::kRawLogHeader)})`<br>`QVERIFY(!QFileInfo::exists(ws.work() + "/../data/clean_session"));` |
| [`sameStartTimeGetsAUniqueFolder`](../../tests/cpp/tst_persistence.cpp#L71) | Aprobada | `QVERIFY(b.openSession(kStart))`<br>`QCOMPARE(b.directory(), a.directory() + "_2")` |
| [`samplesKeepFullPrecisionAndBothClocks`](../../tests/cpp/tst_persistence.cpp#L83) | Aprobada | `QCOMPARE(column(lines, 1, "t_rx_mono_ns"), QString("1000000000"))`<br>`QCOMPARE(column(lines, 1, "invalid"), QString())` |
| [`flagsAndMissingValuesArePersisted`](../../tests/cpp/tst_persistence.cpp#L111) | Aprobada | `QCOMPARE(column(lines, 1, "suspect"), QString("yaw&#124;alt_rel_m"))`<br>`QCOMPARE(column(lines, 1, "press_hpa"), QString())` |
| [`samplesRoundTripThroughTheReader`](../../tests/cpp/tst_persistence.cpp#L132) | Aprobada | `QVERIFY(std::isnan(r.rows[1].temperature))`<br>`QCOMPARE(QString::fromStdString(r.rows[1].date), QString("2001,02"))` |
| [`qualityReasonsRoundTrip`](../../tests/cpp/tst_persistence.cpp#L166) | Aprobada | `QCOMPARE(r.rows[0].noFixMask, d.noFixMask)`<br>`QCOMPARE(r.rows[0].suspectMask, d.suspectMask)` |
| [`samplesWithoutQualityColumnStillRead`](../../tests/cpp/tst_persistence.cpp#L199) | Aprobada | `QCOMPARE(int(next.rows.size()), 1)`<br>`QCOMPARE(next.rows[0].suspectMask, fieldBit(SensorField::Temperature))` |
| [`manifestDescribesTheSession`](../../tests/cpp/tst_persistence.cpp#L229) | Aprobada | `QCOMPARE(counts.value("events").toInt(), 1)`<br>`QCOMPARE(readJsonObject(w.directory() + "/manifest.json"), closed)` |
| [`eventsAreJsonLines`](../../tests/cpp/tst_persistence.cpp#L282) | Aprobada | `QCOMPARE(events[1].value("type").toString(), QString("link"))`<br>`QCOMPARE(events[1].value("t_mono_ns").toInteger(), qint64(1500000000))` |
| [`recordingsHaveNoManifestAndSessionsAreNeverOverwritten`](../../tests/cpp/tst_persistence.cpp#L306) | Aprobada | `QVERIFY(error.contains("no se sobrescribe"))`<br>`QCOMPARE(readJsonObject(ws.path("convertida/manifest.json")).value("state").toString(), QString("closed"))` |
| [`rawLogKeepsExactBytes`](../../tests/cpp/tst_persistence.cpp#L326) | Aprobada | `QCOMPARE(cols[4], QString("4.6X83,\\tA\\\\B,\\x01\\xC3\\xA9\\r"))`<br>`QCOMPARE(TelemetryCsv::unescapeRaw(cols[4].toStdString()), weird)` |
| [`flushPutsDataOnDisk`](../../tests/cpp/tst_persistence.cpp#L348) | Aprobada | `QVERIFY(w.openSession(kStart))`<br>`QCOMPARE(readLines(w.samplesPath()).size(), 4)` |
| [`closeLeavesCompleteFiles`](../../tests/cpp/tst_persistence.cpp#L361) | Aprobada | `QVERIFY(w.openSession(kStart))`<br>`QCOMPARE(readLines(path).size(), 101)` |
| [`recordingUsesTheSamplesFormat`](../../tests/cpp/tst_persistence.cpp#L377) | Aprobada | `QCOMPARE(lines.value(0), samplesHeader())`<br>`QCOMPARE(TelemetryCsv::readFile(rec.samplesPath()).rows.size(), size_t(1))` |
| [`errorLogIsCumulative`](../../tests/cpp/tst_persistence.cpp#L393) | Aprobada | `QCOMPARE(lines[0], QString::fromUtf8(TelemetryCsv::kErrorLogHeader))`<br>`QCOMPARE(lines[1], QString("95.123456789,-74.06412345,2001-02-03,04:05:06.000,9,0.9,Latitud "))` |
| [`legacyCleanSessionIsReadable`](../../tests/cpp/tst_persistence.cpp#L411) | Aprobada | `QCOMPARE(r.rows[0].latitude, 4.628)`<br>`QCOMPARE(r.rows[0].pressure, 752.0f)` |
| [`legacyRecordingIsReadable`](../../tests/cpp/tst_persistence.cpp#L429) | Aprobada | `QCOMPARE(int(r.rows.size()), 1)`<br>`QCOMPARE(r.rows[0].longitude, -74.0641)` |
| [`legacySimulatorFilesAreReadable(raw_telemetry.csv)`](../../tests/cpp/tst_persistence.cpp#L453) | Aprobada | `QCOMPARE(r.rows[0].latitude, 4.65)`<br>`QCOMPARE(r.rows[0].longitude, -69.1)` |
| [`legacySimulatorFilesAreReadable(processed_telemetry.csv (sin encabezado))`](../../tests/cpp/tst_persistence.cpp#L453) | Aprobada | `QCOMPARE(r.rows[0].latitude, 4.65)`<br>`QCOMPARE(r.rows[0].longitude, -69.1)` |
| [`unknownFormatIsReported`](../../tests/cpp/tst_persistence.cpp#L465) | Aprobada | `QVERIFY(r.rows.empty())`<br>`QVERIFY(!r.error.isEmpty())` |

</details>

<details>
<summary>tst_process_supervisor (16)</summary>

| Caso | Resultado | Comprobaciones representativas |
|---|---|---|
| [`startDoesNotBlockAndReportsRunning`](../../tests/cpp/tst_process_supervisor.cpp#L102) | Aprobada | `QVERIFY(!sup.start(probe("p", {"--sleep", "10"})));`<br>`QTRY_COMPARE(int(sup.state("p")), int(ProcessSupervisor::Stopped))` |
| [`normalExitIsFinalEvenWithRestartPolicy`](../../tests/cpp/tst_process_supervisor.cpp#L117) | Aprobada | `QCOMPARE(int(sup.state("p")), int(ProcessSupervisor::Stopped))`<br>`QCOMPARE(sup.restartCount("p"), 0)` |
| [`failureIsRestartedWithGrowingBackoffUpToTheLimit`](../../tests/cpp/tst_process_supervisor.cpp#L131) | Aprobada | `QVERIFY2(restarts[1].contains("en 200 ms"), qPrintable(restarts[1]))`<br>`QVERIFY(sup.lastError("p").contains("código 3"))` |
| [`abnormalTerminationIsAFailure`](../../tests/cpp/tst_process_supervisor.cpp#L155) | Aprobada | `QCOMPARE(finished.first().at(2).toBool(), true)`<br>`QCOMPARE(int(sup.state("p")), int(ProcessSupervisor::Failed))` |
| [`startFailureIsReportedAndNotRetried`](../../tests/cpp/tst_process_supervisor.cpp#L166) | Aprobada | `QVERIFY(!sup.lastError("p").isEmpty())`<br>`QCOMPARE(sup.restartCount("p"), 0)` |
| [`stopKillsAfterTheGracePeriod`](../../tests/cpp/tst_process_supervisor.cpp#L184) | Aprobada | `QCOMPARE(finished.first().at(2).toBool(), false)`<br>`QTRY_VERIFY(!processAlive(pid))` |
| [`stopDuringTheBackoffCancelsTheRestart`](../../tests/cpp/tst_process_supervisor.cpp#L205) | Aprobada | `QCOMPARE(sup.restartCount("p"), 1);`<br>`QCOMPARE(int(sup.state("p")), int(ProcessSupervisor::Stopped))` |
| [`stopAllStopsEverythingWithinTheGrace`](../../tests/cpp/tst_process_supervisor.cpp#L222) | Aprobada | `QCOMPARE(int(sup.state("b")), int(ProcessSupervisor::Stopped))`<br>`QTRY_VERIFY(!processAlive(a) && !processAlive(b))` |
| [`logFileReceivesStdoutAndStderr`](../../tests/cpp/tst_process_supervisor.cpp#L240) | Aprobada | `QCOMPARE(content.count("hola (stderr)"), 2);`<br>`QCOMPARE(content.count("hola\n") + content.count("hola\r\n"), 2)` |
| [`processWarningsReachTheApplicationAndRemainInTheLog`](../../tests/cpp/tst_process_supervisor.cpp#L258) | Aprobada | `QVERIFY(log.open(QIODevice::ReadOnly))`<br>`QCOMPARE(log.readAll().count("BUHO_WARNING Sin teselas"), 2)` |
| [`bigLogFileIsRotatedBeforeStarting`](../../tests/cpp/tst_process_supervisor.cpp#L277) | Aprobada | `QVERIFY(log.readAll().contains("nuevo"))`<br>`QVERIFY(log.size() < 1000)` |
| [`stoppingKillsTheWholeProcessTree`](../../tests/cpp/tst_process_supervisor.cpp#L299) | Aprobada | `QTRY_COMPARE(finished.count(), 1)`<br>`QTRY_VERIFY_WITH_TIMEOUT(!processAlive(grandchild), 5000)` |
| [`orphanedGrandchildDiesWhenTheChildEnds`](../../tests/cpp/tst_process_supervisor.cpp#L318) | Aprobada | `QVERIFY(grandchild > 0)`<br>`QTRY_VERIFY_WITH_TIMEOUT(!processAlive(grandchild), 5000)` |
| [`supervisedChildDiesWithAnAbruptlyClosedApp`](../../tests/cpp/tst_process_supervisor.cpp#L337) | Aprobada | `QVERIFY(child > 0)`<br>`QTRY_VERIFY_WITH_TIMEOUT(!processAlive(child), 5000)` |
| [`bareChildDiesWithTheApplicationJob`](../../tests/cpp/tst_process_supervisor.cpp#L352) | Aprobada | `QVERIFY(child > 0)`<br>`QTRY_VERIFY_WITH_TIMEOUT(!processAlive(child), 5000)` |
| [`withoutJobsTheChildIsOrphaned_control`](../../tests/cpp/tst_process_supervisor.cpp#L367) | Aprobada | `QVERIFY(child > 0)`<br>`QVERIFY2(orphan, "sin Job Object el hijo debía seguir vivo")` |

</details>

<details>
<summary>tst_quality_rules (64)</summary>

| Caso | Resultado | Comprobaciones representativas |
|---|---|---|
| [`defaultsComeFromTheConfiguration`](../../tests/cpp/tst_quality_rules.cpp#L162) | Aprobada | `QVERIFY(!rules.rule(SensorField::Date).checked)`<br>`QVERIFY(rules.rule(SensorField::Servo4).checked)` |
| [`profileChangesOnlyItsKeys`](../../tests/cpp/tst_quality_rules.cpp#L178) | Aprobada | `QCOMPARE(rules.rule(SensorField::AltDiff).spikeFloor, 0.5)`<br>`QCOMPARE(rules.rule(SensorField::Pressure).maxRate, 150.0)` |
| [`hashIdentifiesTheRules`](../../tests/cpp/tst_quality_rules.cpp#L187) | Aprobada | `QVERIFY(rulesWith("quality.spike.k", 3.5).sha256() != a.sha256())`<br>`QVERIFY(rulesWith("quality.fields.lat.range", QJsonArray{-80, 80}).sha256() != a.sha256())` |
| [`brokenRulesAreRejected(rango invertido)`](../../tests/cpp/tst_quality_rules.cpp#L213) | Aprobada | `QVERIFY2(!errors.isEmpty(), qPrintable(key))`<br>`QCOMPARE(rules.sha256(), QualityRules().sha256())` |
| [`brokenRulesAreRejected(tasa negativa)`](../../tests/cpp/tst_quality_rules.cpp#L213) | Aprobada | `QVERIFY2(!errors.isEmpty(), qPrintable(key))`<br>`QCOMPARE(rules.sha256(), QualityRules().sha256())` |
| [`brokenRulesAreRejected(escala negativa)`](../../tests/cpp/tst_quality_rules.cpp#L213) | Aprobada | `QVERIFY2(!errors.isEmpty(), qPrintable(key))`<br>`QCOMPARE(rules.sha256(), QualityRules().sha256())` |
| [`brokenRulesAreRejected(ventana 2)`](../../tests/cpp/tst_quality_rules.cpp#L213) | Aprobada | `QVERIFY2(!errors.isEmpty(), qPrintable(key))`<br>`QCOMPARE(rules.sha256(), QualityRules().sha256())` |
| [`brokenRulesAreRejected(k 0)`](../../tests/cpp/tst_quality_rules.cpp#L213) | Aprobada | `QVERIFY2(!errors.isEmpty(), qPrintable(key))`<br>`QCOMPARE(rules.sha256(), QualityRules().sha256())` |
| [`brokenRulesAreRejected(satélites 1,5)`](../../tests/cpp/tst_quality_rules.cpp#L213) | Aprobada | `QVERIFY2(!errors.isEmpty(), qPrintable(key))`<br>`QCOMPARE(rules.sha256(), QualityRules().sha256())` |
| [`brokenRulesAreRejected(dt 0)`](../../tests/cpp/tst_quality_rules.cpp#L213) | Aprobada | `QVERIFY2(!errors.isEmpty(), qPrintable(key))`<br>`QCOMPARE(rules.sha256(), QualityRules().sha256())` |
| [`brokenRulesAreRejected(clave desconocida)`](../../tests/cpp/tst_quality_rules.cpp#L213) | Aprobada | `QVERIFY2(!errors.isEmpty(), qPrintable(key))`<br>`QCOMPARE(rules.sha256(), QualityRules().sha256())` |
| [`brokenRulesAreRejected(campo desconocido)`](../../tests/cpp/tst_quality_rules.cpp#L213) | Aprobada | `QVERIFY2(!errors.isEmpty(), qPrintable(key))`<br>`QCOMPARE(rules.sha256(), QualityRules().sha256())` |
| [`missingFieldIsRejected`](../../tests/cpp/tst_quality_rules.cpp#L238) | Aprobada | `QVERIFY(errors.join(' ').contains("press_hpa"))` |
| [`rampIsNeverFlagged(lat a 5 Hz)`](../../tests/cpp/tst_quality_rules.cpp#L263) | Aprobada | `QCOMPARE(r.rates(f), 0)`<br>`QCOMPARE(Run::count(r.invalid, f), 0)` |
| [`rampIsNeverFlagged(lat a 50 Hz)`](../../tests/cpp/tst_quality_rules.cpp#L263) | Aprobada | `QCOMPARE(r.rates(f), 0)`<br>`QCOMPARE(Run::count(r.invalid, f), 0)` |
| [`rampIsNeverFlagged(lon a 5 Hz)`](../../tests/cpp/tst_quality_rules.cpp#L263) | Aprobada | `QCOMPARE(r.rates(f), 0)`<br>`QCOMPARE(Run::count(r.invalid, f), 0)` |
| [`rampIsNeverFlagged(lon a 50 Hz)`](../../tests/cpp/tst_quality_rules.cpp#L263) | Aprobada | `QCOMPARE(r.rates(f), 0)`<br>`QCOMPARE(Run::count(r.invalid, f), 0)` |
| [`rampIsNeverFlagged(alt_rel_m a 5 Hz)`](../../tests/cpp/tst_quality_rules.cpp#L263) | Aprobada | `QCOMPARE(r.rates(f), 0)`<br>`QCOMPARE(Run::count(r.invalid, f), 0)` |
| [`rampIsNeverFlagged(alt_rel_m a 50 Hz)`](../../tests/cpp/tst_quality_rules.cpp#L263) | Aprobada | `QCOMPARE(r.rates(f), 0)`<br>`QCOMPARE(Run::count(r.invalid, f), 0)` |
| [`rampIsNeverFlagged(press_hpa a 5 Hz)`](../../tests/cpp/tst_quality_rules.cpp#L263) | Aprobada | `QCOMPARE(r.rates(f), 0)`<br>`QCOMPARE(Run::count(r.invalid, f), 0)` |
| [`rampIsNeverFlagged(press_hpa a 50 Hz)`](../../tests/cpp/tst_quality_rules.cpp#L263) | Aprobada | `QCOMPARE(r.rates(f), 0)`<br>`QCOMPARE(Run::count(r.invalid, f), 0)` |
| [`rampIsNeverFlagged(temp_c a 5 Hz)`](../../tests/cpp/tst_quality_rules.cpp#L263) | Aprobada | `QCOMPARE(r.rates(f), 0)`<br>`QCOMPARE(Run::count(r.invalid, f), 0)` |
| [`rampIsNeverFlagged(temp_c a 50 Hz)`](../../tests/cpp/tst_quality_rules.cpp#L263) | Aprobada | `QCOMPARE(r.rates(f), 0)`<br>`QCOMPARE(Run::count(r.invalid, f), 0)` |
| [`rampIsNeverFlagged(roll a 5 Hz)`](../../tests/cpp/tst_quality_rules.cpp#L263) | Aprobada | `QCOMPARE(r.rates(f), 0)`<br>`QCOMPARE(Run::count(r.invalid, f), 0)` |
| [`rampIsNeverFlagged(roll a 50 Hz)`](../../tests/cpp/tst_quality_rules.cpp#L263) | Aprobada | `QCOMPARE(r.rates(f), 0)`<br>`QCOMPARE(Run::count(r.invalid, f), 0)` |
| [`rampIsNeverFlagged(pitch a 5 Hz)`](../../tests/cpp/tst_quality_rules.cpp#L263) | Aprobada | `QCOMPARE(r.rates(f), 0)`<br>`QCOMPARE(Run::count(r.invalid, f), 0)` |
| [`rampIsNeverFlagged(pitch a 50 Hz)`](../../tests/cpp/tst_quality_rules.cpp#L263) | Aprobada | `QCOMPARE(r.rates(f), 0)`<br>`QCOMPARE(Run::count(r.invalid, f), 0)` |
| [`rampIsNeverFlagged(yaw a 5 Hz)`](../../tests/cpp/tst_quality_rules.cpp#L263) | Aprobada | `QCOMPARE(r.rates(f), 0)`<br>`QCOMPARE(Run::count(r.invalid, f), 0)` |
| [`rampIsNeverFlagged(yaw a 50 Hz)`](../../tests/cpp/tst_quality_rules.cpp#L263) | Aprobada | `QCOMPARE(r.rates(f), 0)`<br>`QCOMPARE(Run::count(r.invalid, f), 0)` |
| [`stepIsFlaggedBriefly(lat)`](../../tests/cpp/tst_quality_rules.cpp#L297) | Aprobada | `QCOMPARE(r.rates(f), 1)`<br>`QVERIFY(r.rate[40] & fieldBit(f))` |
| [`stepIsFlaggedBriefly(lon)`](../../tests/cpp/tst_quality_rules.cpp#L297) | Aprobada | `QCOMPARE(r.rates(f), 1)`<br>`QVERIFY(r.rate[40] & fieldBit(f))` |
| [`stepIsFlaggedBriefly(alt_rel_m)`](../../tests/cpp/tst_quality_rules.cpp#L297) | Aprobada | `QCOMPARE(r.rates(f), 1)`<br>`QVERIFY(r.rate[40] & fieldBit(f))` |
| [`stepIsFlaggedBriefly(press_hpa)`](../../tests/cpp/tst_quality_rules.cpp#L297) | Aprobada | `QCOMPARE(r.rates(f), 1)`<br>`QVERIFY(r.rate[40] & fieldBit(f))` |
| [`stepIsFlaggedBriefly(temp_c)`](../../tests/cpp/tst_quality_rules.cpp#L297) | Aprobada | `QCOMPARE(r.rates(f), 1)`<br>`QVERIFY(r.rate[40] & fieldBit(f))` |
| [`stepIsFlaggedBriefly(roll)`](../../tests/cpp/tst_quality_rules.cpp#L297) | Aprobada | `QCOMPARE(r.rates(f), 1)`<br>`QVERIFY(r.rate[40] & fieldBit(f))` |
| [`stepIsFlaggedBriefly(pitch)`](../../tests/cpp/tst_quality_rules.cpp#L297) | Aprobada | `QCOMPARE(r.rates(f), 1)`<br>`QVERIFY(r.rate[40] & fieldBit(f))` |
| [`stepIsFlaggedBriefly(yaw)`](../../tests/cpp/tst_quality_rules.cpp#L297) | Aprobada | `QCOMPARE(r.rates(f), 1)`<br>`QVERIFY(r.rate[40] & fieldBit(f))` |
| [`noiseIsRarelyFlagged(lat)`](../../tests/cpp/tst_quality_rules.cpp#L328) | Aprobada | `QCOMPARE(r.rates(f), 0)`<br>`QVERIFY2(share < 1.0, qPrintable(QString::number(share)))` |
| [`noiseIsRarelyFlagged(lon)`](../../tests/cpp/tst_quality_rules.cpp#L328) | Aprobada | `QCOMPARE(r.rates(f), 0)`<br>`QVERIFY2(share < 1.0, qPrintable(QString::number(share)))` |
| [`noiseIsRarelyFlagged(alt_rel_m)`](../../tests/cpp/tst_quality_rules.cpp#L328) | Aprobada | `QCOMPARE(r.rates(f), 0)`<br>`QVERIFY2(share < 1.0, qPrintable(QString::number(share)))` |
| [`noiseIsRarelyFlagged(press_hpa)`](../../tests/cpp/tst_quality_rules.cpp#L328) | Aprobada | `QCOMPARE(r.rates(f), 0)`<br>`QVERIFY2(share < 1.0, qPrintable(QString::number(share)))` |
| [`noiseIsRarelyFlagged(temp_c)`](../../tests/cpp/tst_quality_rules.cpp#L328) | Aprobada | `QCOMPARE(r.rates(f), 0)`<br>`QVERIFY2(share < 1.0, qPrintable(QString::number(share)))` |
| [`noiseIsRarelyFlagged(roll)`](../../tests/cpp/tst_quality_rules.cpp#L328) | Aprobada | `QCOMPARE(r.rates(f), 0)`<br>`QVERIFY2(share < 1.0, qPrintable(QString::number(share)))` |
| [`noiseIsRarelyFlagged(pitch)`](../../tests/cpp/tst_quality_rules.cpp#L328) | Aprobada | `QCOMPARE(r.rates(f), 0)`<br>`QVERIFY2(share < 1.0, qPrintable(QString::number(share)))` |
| [`noiseIsRarelyFlagged(yaw)`](../../tests/cpp/tst_quality_rules.cpp#L328) | Aprobada | `QCOMPARE(r.rates(f), 0)`<br>`QVERIFY2(share < 1.0, qPrintable(QString::number(share)))` |
| [`isolatedSpikeIsFlaggedOnce`](../../tests/cpp/tst_quality_rules.cpp#L347) | Aprobada | `QVERIFY(r.rate[30] & fieldBit(SensorField::AltDiff))`<br>`QVERIFY(r.rate[31] & fieldBit(SensorField::AltDiff))` |
| [`angleCrossingIsNotFlagged(roll +0.5°/muestra)`](../../tests/cpp/tst_quality_rules.cpp#L378) | Aprobada | `QCOMPARE(r.spikes(f), 0)`<br>`QCOMPARE(r.rates(f), 0)` |
| [`angleCrossingIsNotFlagged(roll -0.5°/muestra)`](../../tests/cpp/tst_quality_rules.cpp#L378) | Aprobada | `QCOMPARE(r.spikes(f), 0)`<br>`QCOMPARE(r.rates(f), 0)` |
| [`angleCrossingIsNotFlagged(roll +7°/muestra)`](../../tests/cpp/tst_quality_rules.cpp#L378) | Aprobada | `QCOMPARE(r.spikes(f), 0)`<br>`QCOMPARE(r.rates(f), 0)` |
| [`angleCrossingIsNotFlagged(roll -7°/muestra)`](../../tests/cpp/tst_quality_rules.cpp#L378) | Aprobada | `QCOMPARE(r.spikes(f), 0)`<br>`QCOMPARE(r.rates(f), 0)` |
| [`angleCrossingIsNotFlagged(pitch +0.5°/muestra)`](../../tests/cpp/tst_quality_rules.cpp#L378) | Aprobada | `QCOMPARE(r.spikes(f), 0)`<br>`QCOMPARE(r.rates(f), 0)` |
| [`angleCrossingIsNotFlagged(pitch -0.5°/muestra)`](../../tests/cpp/tst_quality_rules.cpp#L378) | Aprobada | `QCOMPARE(r.spikes(f), 0)`<br>`QCOMPARE(r.rates(f), 0)` |
| [`angleCrossingIsNotFlagged(pitch +7°/muestra)`](../../tests/cpp/tst_quality_rules.cpp#L378) | Aprobada | `QCOMPARE(r.spikes(f), 0)`<br>`QCOMPARE(r.rates(f), 0)` |
| [`angleCrossingIsNotFlagged(pitch -7°/muestra)`](../../tests/cpp/tst_quality_rules.cpp#L378) | Aprobada | `QCOMPARE(r.spikes(f), 0)`<br>`QCOMPARE(r.rates(f), 0)` |
| [`angleCrossingIsNotFlagged(yaw +0.5°/muestra)`](../../tests/cpp/tst_quality_rules.cpp#L378) | Aprobada | `QCOMPARE(r.spikes(f), 0)`<br>`QCOMPARE(r.rates(f), 0)` |
| [`angleCrossingIsNotFlagged(yaw -0.5°/muestra)`](../../tests/cpp/tst_quality_rules.cpp#L378) | Aprobada | `QCOMPARE(r.spikes(f), 0)`<br>`QCOMPARE(r.rates(f), 0)` |
| [`angleCrossingIsNotFlagged(yaw +7°/muestra)`](../../tests/cpp/tst_quality_rules.cpp#L378) | Aprobada | `QCOMPARE(r.spikes(f), 0)`<br>`QCOMPARE(r.rates(f), 0)` |
| [`angleCrossingIsNotFlagged(yaw -7°/muestra)`](../../tests/cpp/tst_quality_rules.cpp#L378) | Aprobada | `QCOMPARE(r.spikes(f), 0)`<br>`QCOMPARE(r.rates(f), 0)` |
| [`rateUsesReceptionTime`](../../tests/cpp/tst_quality_rules.cpp#L396) | Aprobada | `QVERIFY(!jumpFlagged(0, rulesWith("quality.rateMinDtS", 0.05)));`<br>`QVERIFY(!jumpFlagged(10000000, rulesWith("quality.fields.alt_rel_m.maxRate", 0)));` |
| [`withoutReceptionTimesRateIsNotEvaluated`](../../tests/cpp/tst_quality_rules.cpp#L419) | Aprobada | `QCOMPARE(b.rateMask, 0u)`<br>`QVERIFY(b.isInvalid(SensorField::Latitude))` |
| [`noFixFlagsOnlyThePosition`](../../tests/cpp/tst_quality_rules.cpp#L437) | Aprobada | `QCOMPARE(flagsFor(0, rulesWith("quality.fix.minSats", 0)).noFixMask, 0u)`<br>`QCOMPARE(noLat.noFixMask, fieldBit(SensorField::Longitude));` |
| [`missingValuesAreSkipped`](../../tests/cpp/tst_quality_rules.cpp#L466) | Aprobada | `QCOMPARE(r.changed, 0)`<br>`QCOMPARE(r.spikes(SensorField::Pressure) + r.rates(SensorField::Pressure), 0)` |
| [`rangeBoundsAreInclusive`](../../tests/cpp/tst_quality_rules.cpp#L479) | Aprobada | `QCOMPARE(d.invalidMask, 0u)`<br>`QCOMPARE(hot.invalidMask, fieldBit(SensorField::Temperature))` |
| [`sameInputSameFlags`](../../tests/cpp/tst_quality_rules.cpp#L498) | Aprobada | `QCOMPARE(ra.rate, rb.rate)`<br>`QCOMPARE(run(b, SensorField::AltDiff, values, 20.0).spike, ra.spike)` |

</details>

<details>
<summary>tst_rangechecker (25)</summary>

| Caso | Resultado | Comprobaciones representativas |
|---|---|---|
| [`defaultLevels(presión 752 (Bogotá) -> Warning)`](../../tests/cpp/tst_rangechecker.cpp#L65) | Aprobada | `QCOMPARE(checker.check(field, value), expected)` |
| [`defaultLevels(presión 1013.25 -> OK)`](../../tests/cpp/tst_rangechecker.cpp#L65) | Aprobada | `QCOMPARE(checker.check(field, value), expected)` |
| [`defaultLevels(presión 650 -> Critical)`](../../tests/cpp/tst_rangechecker.cpp#L65) | Aprobada | `QCOMPARE(checker.check(field, value), expected)` |
| [`defaultLevels(satélites 6 -> OK)`](../../tests/cpp/tst_rangechecker.cpp#L65) | Aprobada | `QCOMPARE(checker.check(field, value), expected)` |
| [`defaultLevels(satélites 5 -> Warning)`](../../tests/cpp/tst_rangechecker.cpp#L65) | Aprobada | `QCOMPARE(checker.check(field, value), expected)` |
| [`defaultLevels(satélites 3 -> Critical)`](../../tests/cpp/tst_rangechecker.cpp#L65) | Aprobada | `QCOMPARE(checker.check(field, value), expected)` |
| [`defaultLevels(HDOP 0.5 -> OK)`](../../tests/cpp/tst_rangechecker.cpp#L65) | Aprobada | `QCOMPARE(checker.check(field, value), expected)` |
| [`defaultLevels(HDOP 2.5 -> Warning)`](../../tests/cpp/tst_rangechecker.cpp#L65) | Aprobada | `QCOMPARE(checker.check(field, value), expected)` |
| [`defaultLevels(HDOP 6 -> Critical)`](../../tests/cpp/tst_rangechecker.cpp#L65) | Aprobada | `QCOMPARE(checker.check(field, value), expected)` |
| [`defaultLevels(yaw 30 -> OK)`](../../tests/cpp/tst_rangechecker.cpp#L65) | Aprobada | `QCOMPARE(checker.check(field, value), expected)` |
| [`defaultLevels(yaw 50 -> Warning)`](../../tests/cpp/tst_rangechecker.cpp#L65) | Aprobada | `QCOMPARE(checker.check(field, value), expected)` |
| [`defaultLevels(yaw 90 (rumbo este) -> Critical)`](../../tests/cpp/tst_rangechecker.cpp#L65) | Aprobada | `QCOMPARE(checker.check(field, value), expected)` |
| [`defaultLevels(roll 35 -> Warning)`](../../tests/cpp/tst_rangechecker.cpp#L65) | Aprobada | `QCOMPARE(checker.check(field, value), expected)` |
| [`defaultLevels(roll -50 -> Critical)`](../../tests/cpp/tst_rangechecker.cpp#L65) | Aprobada | `QCOMPARE(checker.check(field, value), expected)` |
| [`defaultLevels(pitch 40 -> Warning)`](../../tests/cpp/tst_rangechecker.cpp#L65) | Aprobada | `QCOMPARE(checker.check(field, value), expected)` |
| [`defaultLevels(AltDiff 600 -> Warning)`](../../tests/cpp/tst_rangechecker.cpp#L65) | Aprobada | `QCOMPARE(checker.check(field, value), expected)` |
| [`defaultLevels(AltDiff 1200 -> Critical)`](../../tests/cpp/tst_rangechecker.cpp#L65) | Aprobada | `QCOMPARE(checker.check(field, value), expected)` |
| [`defaultLevels(AltDiff -15 -> Warning)`](../../tests/cpp/tst_rangechecker.cpp#L65) | Aprobada | `QCOMPARE(checker.check(field, value), expected)` |
| [`defaultLevels(temperatura 50 -> Warning)`](../../tests/cpp/tst_rangechecker.cpp#L65) | Aprobada | `QCOMPARE(checker.check(field, value), expected)` |
| [`defaultLevels(temperatura -15 -> Critical)`](../../tests/cpp/tst_rangechecker.cpp#L65) | Aprobada | `QCOMPARE(checker.check(field, value), expected)` |
| [`defaultLevels(latitud: sin regla -> OK)`](../../tests/cpp/tst_rangechecker.cpp#L65) | Aprobada | `QCOMPARE(checker.check(field, value), expected)` |
| [`defaultLevels(servo: sin regla -> OK)`](../../tests/cpp/tst_rangechecker.cpp#L65) | Aprobada | `QCOMPARE(checker.check(field, value), expected)` |
| [`pressureThresholdsAreConfigurable`](../../tests/cpp/tst_rangechecker.cpp#L77) | Aprobada | `QCOMPARE(fallback.check(SensorField::Pressure, 752.0), RangeChecker::Warning)`<br>`QCOMPARE(fallback.check(SensorField::Pressure, 650.0), RangeChecker::Critical)` |
| [`invalidPressureLimitsAreRejected`](../../tests/cpp/tst_rangechecker.cpp#L104) | Aprobada | `QVERIFY(!checker.setPressureLimits(800.0, 700.0, 650.0, 850.0));`<br>`QCOMPARE(checker.check(SensorField::Pressure, 752.0), RangeChecker::Warning);` |
| [`setRangeOverridesDefault`](../../tests/cpp/tst_rangechecker.cpp#L111) | Aprobada | `QCOMPARE(checker.check(SensorField::Pressure, 752.0), RangeChecker::OK)` |

</details>

<details>
<summary>tst_sensordata (8)</summary>

| Caso | Resultado | Comprobaciones representativas |
|---|---|---|
| [`validSampleKeepsThePublishedFormat`](../../tests/cpp/tst_sensordata.cpp#L20) | Aprobada | `QCOMPARE(sample().serialize(),` |
| [`emptyRecordHasNoInventedValues`](../../tests/cpp/tst_sensordata.cpp#L28) | Aprobada | `QCOMPARE(SensorData{}.serialize(), QString(16, QChar(',')))`<br>`QVERIFY(std::isnan(SensorData{}.numeric(SensorField::Satellites)))` |
| [`invalidAndAbsentFieldsArePublishedEmpty`](../../tests/cpp/tst_sensordata.cpp#L34) | Aprobada | `QCOMPARE(f[15], QString());`<br>`QCOMPARE(f[16], QString("18.00"))` |
| [`deserializeNeverTurnsUnreadableFieldsIntoZero`](../../tests/cpp/tst_sensordata.cpp#L50) | Aprobada | `QCOMPARE(s.longitude, -74.064)`<br>`QCOMPARE(s.AltDiff, 10.5f)` |
| [`deserializeReportsShortLines`](../../tests/cpp/tst_sensordata.cpp#L62) | Aprobada | `QCOMPARE(ok, false)`<br>`QVERIFY(std::isnan(s.AltDiff))` |
| [`deserializeReadsEmptyFieldsAsMissing`](../../tests/cpp/tst_sensordata.cpp#L70) | Aprobada | `QVERIFY(std::isnan(s.numeric(SensorField::Pressure)))`<br>`QCOMPARE(s.numeric(SensorField::Longitude), -74.06412345)` |
| [`roundTripKeepsPublishedPrecision`](../../tests/cpp/tst_sensordata.cpp#L83) | Aprobada | `QCOMPARE(back.latitude, 4.62834567)`<br>`QCOMPARE(back.date, d.date)` |
| [`numericHidesInvalidValues`](../../tests/cpp/tst_sensordata.cpp#L97) | Aprobada | `QCOMPARE(d.numeric(SensorField::Roll), 1.0)`<br>`QCOMPARE(d.Yaw, 10.0f);` |

</details>

<details>
<summary>tst_serial_reader (2)</summary>

| Caso | Resultado | Comprobaciones representativas |
|---|---|---|
| [`realPortOpensAndClosesInsideTheAcquisitionThread`](../../tests/cpp/tst_serial_reader.cpp#L37) | Aprobada | `QVERIFY(thread.wait(5000))`<br>`QTRY_VERIFY(!alive);` |
| [`virtualPairDeliversPartialAndOversizedLines`](../../tests/cpp/tst_serial_reader.cpp#L75) | Aprobada en ejecución adicional | `QCOMPARE(lines.at(1).at(0).toByteArray(), QByteArray("DEF\n"))`<br>`QCOMPARE(discarded.count(), 1)` |

</details>

<details>
<summary>tst_session_exit (2)</summary>

| Caso | Resultado | Comprobaciones representativas |
|---|---|---|
| [`normalQuitLeavesCompleteFiles`](../../tests/cpp/tst_session_exit.cpp#L43) | Aprobada | `QCOMPARE(readLines(dir + "/samples.csv").size(), 4);`<br>`QCOMPARE(readLines(dir + "/raw.log").size(), 4)` |
| [`forcedExitKeepsWhatWasFlushed`](../../tests/cpp/tst_session_exit.cpp#L55) | Aprobada | `QCOMPARE(sessions.size(), 1)`<br>`QCOMPARE(readLines(sessions.first().absoluteFilePath() + "/samples.csv").size(), 4)` |

</details>

<details>
<summary>tst_session_tools (13)</summary>

| Caso | Resultado | Comprobaciones representativas |
|---|---|---|
| [`reprocessingReproducesTheLiveSession`](../../tests/cpp/tst_session_tools.cpp#L240) | Aprobada | `QVERIFY(derived.value("files").toObject().value("events").isNull())`<br>`QCOMPARE(derived.value("counts").toObject().value("raw_status").toObject(), status)` |
| [`reprocessingUsesTheRulesOfTheSession`](../../tests/cpp/tst_session_tools.cpp#L279) | Aprobada | `QVERIFY2(same.ok, qPrintable(same.error))`<br>`QCOMPARE(bytes(same.output + "/samples.csv"), bytes(live + "/samples.csv"))` |
| [`otherRulesChangeOnlyTheFlags`](../../tests/cpp/tst_session_tools.cpp#L295) | Aprobada | `QVERIFY(changed > 0)`<br>`QCOMPARE(column(b, 1, "invalid").contains("temp_c"), column(b, 1, "temp_c").toDouble() > 18.02)` |
| [`preStage3SessionAndOverwriteProtection`](../../tests/cpp/tst_session_tools.cpp#L320) | Aprobada | `QVERIFY(again.error.contains("no se sobrescribe"))`<br>`QVERIFY(!SessionTools::reprocess(ws.path("no-existe"), rules, ws.path("x")).ok)` |
| [`legacyFilesConvertWithoutChangingValues(raw_telemetry.csv)`](../../tests/cpp/tst_session_tools.cpp#L346) | Aprobada | `QCOMPARE(m.value("started_utc").toString(), QString("2025-06-24T12:34:56.000Z"))`<br>`QVERIFY(!source.value("notes").toArray().isEmpty())` |
| [`legacyFilesConvertWithoutChangingValues(processed_telemetry.csv)`](../../tests/cpp/tst_session_tools.cpp#L346) | Aprobada | `QCOMPARE(m.value("started_utc").toString(), QString("2025-06-24T12:34:56.000Z"))`<br>`QVERIFY(!source.value("notes").toArray().isEmpty())` |
| [`cleanSessionConversionNotesItsPrecision`](../../tests/cpp/tst_session_tools.cpp#L382) | Aprobada | `QCOMPARE(source.value("format").toString(), QString("legacy-clean-session"))`<br>`QVERIFY(source.value("notes").toArray().last().toString().contains("3 decimales"))` |
| [`precisionRoundTrip`](../../tests/cpp/tst_session_tools.cpp#L400) | Aprobada | `QCOMPARE(legacy.rows.size(), written.size())`<br>`QVERIFY(sameBits(legacy.rows[i].stored(SensorField(f)), written[i].stored(SensorField(f))))` |
| [`legacyExportFormat`](../../tests/cpp/tst_session_tools.cpp#L444) | Aprobada | `QVERIFY(!again.ok)`<br>`QVERIFY(again.error.contains("no se sobrescribe"))` |
| [`sessionFixturesMatchTheCode`](../../tests/cpp/tst_session_tools.cpp#L470) | Aprobada | `QCOMPARE(normalizedManifest(generated), readJsonObject(fixture + "/manifest.json"))`<br>`QVERIFY2(readAll(generated + "/" + f) == expected, qPrintable(name + "/" + f))` |
| [`realSessionHasTheShapeOfTheFixture`](../../tests/cpp/tst_session_tools.cpp#L516) | Aprobada | `QCOMPARE(readLines(dir + "/samples.csv").value(0), readLines(kFixtureDir + "/live/samples.csv").value(0))`<br>`QCOMPARE(readLines(dir + "/raw.log").value(0), readLines(kFixtureDir + "/live/raw.log").value(0))` |
| [`interruptedSessionIsRecoveredWithoutTouchingIt`](../../tests/cpp/tst_session_tools.cpp#L559) | Aprobada | `QVERIFY(SessionTools::unclosedSessions(sessions).isEmpty());`<br>`QVERIFY(!SessionTools::recover(dir).ok);` |
| [`commandLineTool`](../../tests/cpp/tst_session_tools.cpp#L595) | Aprobada | `QCOMPARE(runTool({"desconocida", live}, &output), 2)`<br>`QCOMPARE(runTool({"reprocess"}, &output), 2)` |

</details>

<details>
<summary>tst_sessionclock (4)</summary>

| Caso | Resultado | Comprobaciones representativas |
|---|---|---|
| [`firstSampleStartsCounting`](../../tests/cpp/tst_sessionclock.cpp#L16) | Aprobada | `QTRY_VERIFY(clock.elapsedSeconds() >= 3)`<br>`QCOMPARE(started.count(), 1);` |
| [`signalLossStopsAndResumes`](../../tests/cpp/tst_sessionclock.cpp#L32) | Aprobada | `QCOMPARE(lost.at(0).at(0).toBool(), true)`<br>`QCOMPARE(lost.at(1).at(0).toBool(), false)` |
| [`resetStartsANewSession`](../../tests/cpp/tst_sessionclock.cpp#L51) | Aprobada | `QVERIFY(!clock.startedAt().isValid())`<br>`QCOMPARE(started.count(), 1)` |
| [`formatIsHoursMinutesSeconds`](../../tests/cpp/tst_sessionclock.cpp#L65) | Aprobada | `QCOMPARE(SessionClock::format(0), QString("00:00:00"))`<br>`QCOMPARE(SessionClock::format(3725), QString("01:02:05"))` |

</details>

<details>
<summary>tst_telemetry_v1 (7)</summary>

| Caso | Resultado | Comprobaciones representativas |
|---|---|---|
| [`eachMessageIsOneJsonLine`](../../tests/cpp/tst_telemetry_v1.cpp#L81) | Aprobada | `QCOMPARE(error.error, QJsonParseError::NoError)`<br>`QCOMPARE(parse(m).value("v").toInt(), 1)` |
| [`validSampleCarriesTimesFieldsAndQuality`](../../tests/cpp/tst_telemetry_v1.cpp#L93) | Aprobada | `QCOMPARE(f.value("servo").toArray().size(), 4)`<br>`QCOMPARE(q.value(key).toString(), QString("ok"))` |
| [`missingInvalidAndSuspectValues`](../../tests/cpp/tst_telemetry_v1.cpp#L117) | Aprobada | `QCOMPARE(q.value("servo").toArray().at(2).toString(), QString("missing"))`<br>`QVERIFY(m.value("t_gps").isNull())` |
| [`unknownReceptionTimeIsNull`](../../tests/cpp/tst_telemetry_v1.cpp#L134) | Aprobada | `QCOMPARE(m.value("t_rx_mono_ns").toDouble(), 600000000.0)`<br>`QCOMPARE(m.value("mode").toString(), QString("replay"))` |
| [`replayedSamplesSayReplay`](../../tests/cpp/tst_telemetry_v1.cpp#L143) | Aprobada | `QCOMPARE(parse(TelemetryV1::telemetry(d, kSession)).value("mode").toString(), QString("replay"))`<br>`QCOMPARE(parse(TelemetryV1::sessionStarted(kSession, true, kNow)).value("mode").toString(), QString("replay"))` |
| [`controlMessages`](../../tests/cpp/tst_telemetry_v1.cpp#L151) | Aprobada | `QVERIFY(idle.value("session").isNull())`<br>`QVERIFY(idle.value("last_sample_age_ms").isNull())` |
| [`referenceMessagesAreUnchanged`](../../tests/cpp/tst_telemetry_v1.cpp#L167) | Aprobada | `QVERIFY2(in.open(QIODevice::ReadOnly), "falta la referencia: grabar con BUHO_RECORD_CONTRACT=1")`<br>`QCOMPARE(actual, expected)` |

</details>

<details>
<summary>tst_theme (11)</summary>

| Caso | Resultado | Comprobaciones representativas |
|---|---|---|
| [`wcagFormula`](../../tests/cpp/tst_theme.cpp#L38) | Aprobada | `QVERIFY(qAbs(Theme::contrast(Qt::white, QColor("#FF0000")) - 4.0) < 0.01)`<br>`QVERIFY(qAbs(Theme::contrast(QColor("#0000FF"), Qt::black) - 2.44) < 0.01)` |
| [`textContrast(dark)`](../../tests/cpp/tst_theme.cpp#L54) | Aprobada | `QVERIFY(Theme::contrast(p.onCrit, p.crit) >= 4.5);`<br>`QVERIFY2(Theme::contrast(p.text, tint) >= 4.5, qPrintable(tint.name()))` |
| [`textContrast(light)`](../../tests/cpp/tst_theme.cpp#L54) | Aprobada | `QVERIFY(Theme::contrast(p.onCrit, p.crit) >= 4.5);`<br>`QVERIFY2(Theme::contrast(p.text, tint) >= 4.5, qPrintable(tint.name()))` |
| [`chartContrast(dark)`](../../tests/cpp/tst_theme.cpp#L74) | Aprobada | `QVERIFY2(c >= 3.0, qPrintable(QString("%1 sobre %2: %3").arg(series.name(), bg.name()).arg(c)))`<br>`QCOMPARE(QSet<QRgb>({p.family[0].rgb(), p.family[1].rgb(), p.family[2].rgb(), p.family[3].rgb()}).size(), 4)` |
| [`chartContrast(light)`](../../tests/cpp/tst_theme.cpp#L74) | Aprobada | `QVERIFY2(c >= 3.0, qPrintable(QString("%1 sobre %2: %3").arg(series.name(), bg.name()).arg(c)))`<br>`QCOMPARE(QSet<QRgb>({p.family[0].rgb(), p.family[1].rgb(), p.family[2].rgb(), p.family[3].rgb()}).size(), 4)` |
| [`levelsHaveGlyphAndText`](../../tests/cpp/tst_theme.cpp#L88) | Aprobada | `QCOMPARE(glyphs.size(), 4)`<br>`QCOMPARE(names.size(), 4)` |
| [`styleSheetComesFromTokens(dark)`](../../tests/cpp/tst_theme.cpp#L100) | Aprobada | `QVERIFY2(pt >= Theme::Type::caption, qPrintable(QString::number(pt)))`<br>`QVERIFY(count >= 4)` |
| [`styleSheetComesFromTokens(light)`](../../tests/cpp/tst_theme.cpp#L100) | Aprobada | `QVERIFY2(pt >= Theme::Type::caption, qPrintable(QString::number(pt)))`<br>`QVERIFY(count >= 4)` |
| [`uiCodeHasNoPixelFonts`](../../tests/cpp/tst_theme.cpp#L120) | Aprobada | `QVERIFY2(offenders.isEmpty(), qPrintable(offenders.join(", ")))` |
| [`themeIsAppliedAndSaved`](../../tests/cpp/tst_theme.cpp#L138) | Aprobada | `QCOMPARE(Theme::modeFromName("LIGHT"), Theme::Mode::Light)`<br>`QCOMPARE(Theme::modeFromName("otro"), Theme::Mode::Dark)` |
| [`notificationsAreGroupedAndAcknowledged`](../../tests/cpp/tst_theme.cpp#L159) | Aprobada | `QCOMPARE(center.all().size(), 3);`<br>`QCOMPARE(center.all().size(), NotificationCenter::kMaxKept);` |

</details>

<details>
<summary>tst_trajectory_window (14)</summary>

| Caso | Resultado | Comprobaciones representativas |
|---|---|---|
| [`resizingPreservesTheUsersZoom`](../../tests/cpp/tst_trajectory_window.cpp#L112) | Aprobada en ejecución adicional | `QTRY_COMPARE(graph->size(), initialSize)`<br>`QVERIFY(std::abs(camera->zoomLevel() - adjusted) < 0.5f)` |
| [`cameraRendererPreservesRowsAndUpdatesTheTexture`](../../tests/cpp/tst_trajectory_window.cpp#L133) | Aprobada en ejecución adicional | `QCOMPARE(drawn.pixelColor(drawn.width() / 2, drawn.height() * 3 / 4).blue(), 255)`<br>`QCOMPARE(updated.pixelColor(updated.width() / 2, updated.height() / 2).green(), 255)` |
| [`cameraCardShowsMeasuredFpsAndResolution`](../../tests/cpp/tst_trajectory_window.cpp#L161) | Aprobada | `QCOMPARE(labelText(&cam, "cameraResolution"), QString("Resolución: --"))`<br>`QVERIFY(labelText(&cam, "cameraStatus").contains("DESCONECTADO"))` |
| [`cameraCardShowsTheSourceResolution`](../../tests/cpp/tst_trajectory_window.cpp#L190) | Aprobada | `QCOMPARE(labelText(&cam, "cameraResolution"), QString("Resolución: 1280×720"))` |
| [`cameraClickCountsOnRelease`](../../tests/cpp/tst_trajectory_window.cpp#L200) | Aprobada | `QCOMPARE(clicked.count(), 0)`<br>`QCOMPARE(clicked.count(), 1)` |
| [`pictureInPictureDragsFromAThumbnail`](../../tests/cpp/tst_trajectory_window.cpp#L216) | Aprobada | `QCOMPARE(clickedA.count(), 0);`<br>`QCOMPARE(clickedA.count(), 1);` |
| [`pictureInPictureStaysInsideTheArea`](../../tests/cpp/tst_trajectory_window.cpp#L247) | Aprobada | `QTRY_VERIFY(area.rect().contains(pip->geometry()))`<br>`QCOMPARE(pip->pos(), at)` |
| [`trajectoryIsInMetresFromTheFirstFix`](../../tests/cpp/tst_trajectory_window.cpp#L275) | Aprobada en ejecución adicional | `QCOMPARE(g->axisX()->max() - g->axisX()->min(), g->axisZ()->max() - g->axisZ()->min())`<br>`QVERIFY(g->axisX()->min() <= 0.0f && g->axisX()->max() >= 110.9f)` |
| [`axisLabelsAreInDegrees`](../../tests/cpp/tst_trajectory_window.cpp#L327) | Aprobada | `QCOMPARE(GeoAxisFormatter::decimalsFor(1000.0), 4);`<br>`QCOMPARE(GeoAxisFormatter::decimalsFor(1000000.0), 1);` |
| [`resetKeepsTheThemeColourAndOrigin`](../../tests/cpp/tst_trajectory_window.cpp#L342) | Aprobada en ejecución adicional | `QCOMPARE(rig.window->scatter()->seriesList().at(0)->baseColor(), expected)`<br>`QCOMPARE(rig.window->origin()->originLatitude(), 10.0)` |
| [`doubleClickPutsTheTrajectoryFullWindowWithTheCamerasOnTop`](../../tests/cpp/tst_trajectory_window.cpp#L360) | Aprobada en ejecución adicional | `QTRY_VERIFY(rig.window->camerasContainer()->isVisible())`<br>`QVERIFY(!rig.window->pictureInPicture()->isVisible())` |
| [`pictureInPictureIsOverTheViewsNotTheToolbar`](../../tests/cpp/tst_trajectory_window.cpp#L394) | Aprobada en ejecución adicional | `QVERIFY(pip->isAncestorOf(rig.window->trajectoryContainer()))`<br>`QVERIFY(rig.window->trajectoryContainer()->isVisible())` |
| [`trajectoryThumbnailActsLikeACameraThumbnail`](../../tests/cpp/tst_trajectory_window.cpp#L417) | Aprobada en ejecución adicional | `QTRY_VERIFY(rig.window->camerasContainer()->isHidden())`<br>`QTRY_VERIFY(rig.window->trajectoryContainer()->width() > rig.window->width() * 0.9)` |
| [`fitsASmallLaptopScreen`](../../tests/cpp/tst_trajectory_window.cpp#L453) | Aprobada en ejecución adicional | `QVERIFY2(min.width() <= 1093 && min.height() <= 545, qPrintable(QString("%1x%2").arg(min.width()).arg(min.height())))` |

</details>

<details>
<summary>tst_video_mailbox (8)</summary>

| Caso | Resultado | Comprobaciones representativas |
|---|---|---|
| [`channelStopsInLessThanASecondWithoutVideo`](../../tests/cpp/tst_video_mailbox.cpp#L83) | Aprobada | `QVERIFY2(elapsed.elapsed() < 1000, qPrintable(QString("%1 ms").arg(elapsed.elapsed())))`<br>`QVERIFY(!receiverHasBound())` |
| [`sourceSizeComesFromTheFfmpegReport`](../../tests/cpp/tst_video_mailbox.cpp#L103) | Aprobada | `QVERIFY(VideoManager::isProblemLine("[in#0 @ 0000] [error] Error opening input"))`<br>`QVERIFY(!VideoManager::isProblemLine("[info] Stream #0:0: Video: h264, 1280x720"))` |
| [`receiverListensOnTheConfiguredAddress`](../../tests/cpp/tst_video_mailbox.cpp#L122) | Aprobada | `QVERIFY(VideoManager::cliInputUrl("", 5602).contains("localaddr=127.0.0.1&"));`<br>`QVERIFY(local.contains(QLatin1String(option)));` |
| [`ffmpegIsNotLaunchedUntilVideoArrives`](../../tests/cpp/tst_video_mailbox.cpp#L136) | Aprobada | `QCOMPARE(launches.load(), 0)`<br>`QTRY_VERIFY_WITH_TIMEOUT((camera.writeDatagram(packet, QHostAddress::LocalHost, port), launches.load() > 0), 5000)` |
| [`ffmpegNextToTheAppWinsOverThePath`](../../tests/cpp/tst_video_mailbox.cpp#L167) | Aprobada | `QCOMPARE(VideoManager(0, QString()).findFfmpegExecutable(), bundled);`<br>`QCOMPARE(QFileInfo(VideoManager(0, configured).findFfmpegExecutable()).absoluteFilePath(),` |
| [`lastFrameWins`](../../tests/cpp/tst_video_mailbox.cpp#L208) | Aprobada | `QCOMPARE(s.dropped, quint64(2))`<br>`QVERIFY(box.put(frameOf(4)));` |
| [`memoryStaysBoundedWhileTheInterfaceIsBlocked`](../../tests/cpp/tst_video_mailbox.cpp#L229) | Aprobada | `QVERIFY2(boxGrowth < 30.0, qPrintable(QString::number(boxGrowth)))`<br>`QVERIFY2(queuedGrowth > 200.0, qPrintable(QString::number(queuedGrowth)));` |
| [`fourCamerasAt30Fps`](../../tests/cpp/tst_video_mailbox.cpp#L297) | Aprobada en ejecución adicional | `QVERIFY2(droppedDuringBlock[c] > 0, "una cámara dejó de producir durante el bloqueo")`<br>`QVERIFY2(grown < 30.0, qPrintable(QString("Memoria privada durante el bloqueo: +%1 MiB").arg(grown)))` |

</details>

<details>
<summary>tst_view_buffers (16)</summary>

| Caso | Resultado | Comprobaciones representativas |
|---|---|---|
| [`fewPointsAreDrawnAsTheyAre`](../../tests/cpp/tst_view_buffers.cpp#L40) | Aprobada | `QCOMPARE(b.appended(), quint64(10))`<br>`QCOMPARE(b.last().v, 13.5)` |
| [`memoryIsBounded`](../../tests/cpp/tst_view_buffers.cpp#L56) | Aprobada | `QVERIFY(!b.truncated())`<br>`QCOMPARE(b.storedPoints(), std::size_t(0))` |
| [`foldedHistoryKeepsRealExtremes`](../../tests/cpp/tst_view_buffers.cpp#L74) | Aprobada | `QCOMPARE(seenLo, lo)`<br>`QCOMPARE(seenHi, hi)` |
| [`reductionKeepsShapeSpikeAndLastPoint(todo, 400 px)`](../../tests/cpp/tst_view_buffers.cpp#L126) | Aprobada | `QCOMPARE(v.constLast(), lastIn)`<br>`QVERIFY2(found, "el pico desapareció al reducir")` |
| [`reductionKeepsShapeSpikeAndLastPoint(60 s, 1000 px)`](../../tests/cpp/tst_view_buffers.cpp#L126) | Aprobada | `QCOMPARE(v.constLast(), lastIn)`<br>`QVERIFY2(found, "el pico desapareció al reducir")` |
| [`reductionKeepsShapeSpikeAndLastPoint(tramo antiguo)`](../../tests/cpp/tst_view_buffers.cpp#L126) | Aprobada | `QCOMPARE(v.constLast(), lastIn)`<br>`QVERIFY2(found, "el pico desapareció al reducir")` |
| [`reductionKeepsShapeSpikeAndLastPoint(mínimo)`](../../tests/cpp/tst_view_buffers.cpp#L126) | Aprobada | `QCOMPARE(v.constLast(), lastIn)`<br>`QVERIFY2(found, "el pico desapareció al reducir")` |
| [`nearestPoint`](../../tests/cpp/tst_view_buffers.cpp#L164) | Aprobada | `QVERIFY(qAbs(b.nearest(-5.0)->t - 0.0) < 1e-6)`<br>`QVERIFY(qAbs(b.nearest(500.0)->t - 99.9) < 1e-6)` |
| [`timeNeverGoesBack`](../../tests/cpp/tst_view_buffers.cpp#L183) | Aprobada | `QCOMPARE(b.last().t, 5.0)`<br>`QVERIFY(sortedByTime(b.visible(0.0, 10.0, 100)))` |
| [`reductionCostWithTwoHours`](../../tests/cpp/tst_view_buffers.cpp#L193) | Aprobada | `QVERIFY(b.storedPoints() < 65536 + 2 * 7200 + 1)`<br>`QVERIFY(total > 0)` |
| [`trajectoryKeepsTrailAndHistory`](../../tests/cpp/tst_view_buffers.cpp#L211) | Aprobada | `QVERIFY(tr.points().isEmpty() && tr.trail().isEmpty())`<br>`QCOMPARE(tr.stride(), 1)` |
| [`trajectoryIsBoundedAndUniform`](../../tests/cpp/tst_view_buffers.cpp#L233) | Aprobada | `QVERIFY(compactions <= 12)`<br>`QCOMPARE(tr.received(), quint64(n))` |
| [`localTangentPlaneGivesMetresFromTheOrigin`](../../tests/cpp/tst_view_buffers.cpp#L251) | Aprobada | `QVERIFY(std::abs(n.north + s.north) < 0.01)`<br>`QVERIFY2(std::abs(far.up + 7.8) < 0.2, qPrintable(QString::number(far.up, 'f', 3)))` |
| [`localTangentPlaneRoundTrip`](../../tests/cpp/tst_view_buffers.cpp#L276) | Aprobada | `QVERIFY(std::abs(g.longitude - p[1]) < 1e-8)`<br>`QVERIFY(std::abs(g.height - p[2]) < 1e-3)` |
| [`rocketMeshFromTheCadModel`](../../tests/cpp/tst_view_buffers.cpp#L290) | Aprobada | `QCOMPARE(RocketMesh::fromStl(ascii)->triangleCount(), 1)`<br>`QVERIFY(!RocketMesh::fromStl("no es un STL").has_value())` |
| [`horizontalAxesShareTheSameScale`](../../tests/cpp/tst_view_buffers.cpp#L321) | Aprobada | `QCOMPARE(still.northMin, -7.0f)`<br>`QCOMPARE(still.northMax, 3.0f)` |

</details>

| Entrada CTest adicional | Resultado | Comprobación |
|---|---|---|
| [`core_dependencies`](../../tests/check_core_dependencies.cmake) | Aprobada | El núcleo conserva sus dependencias permitidas. |
| [`no_singletons`](../../tests/check_no_singletons.cmake) | Aprobada | Las dependencias de aplicación se inyectan. |
| [`app_self_test`](../../Source_Files/DeploymentCheck.cpp) | Aprobada | La aplicación arranca en modo autodiagnóstico y redacta el informe. |

<details>
<summary>test_attitude_rotation (8)</summary>

| Caso | Resultado | Comprobaciones representativas |
|---|---|---|
| [`test_orientation_matches_zyx_reference[angles0]`](../../tests/python/test_attitude_rotation.py#L53) | Aprobada | `g_col == pytest.approx(w_col, abs=1e-3)` |
| [`test_orientation_matches_zyx_reference[angles1]`](../../tests/python/test_attitude_rotation.py#L53) | Aprobada | `g_col == pytest.approx(w_col, abs=1e-3)` |
| [`test_orientation_matches_zyx_reference[angles2]`](../../tests/python/test_attitude_rotation.py#L53) | Aprobada | `g_col == pytest.approx(w_col, abs=1e-3)` |
| [`test_orientation_matches_zyx_reference[angles3]`](../../tests/python/test_attitude_rotation.py#L53) | Aprobada | `g_col == pytest.approx(w_col, abs=1e-3)` |
| [`test_orientation_matches_zyx_reference[angles4]`](../../tests/python/test_attitude_rotation.py#L53) | Aprobada | `g_col == pytest.approx(w_col, abs=1e-3)` |
| [`test_nose_points_down_with_pitch_after_yaw`](../../tests/python/test_attitude_rotation.py#L61) | Aprobada | `nose == pytest.approx([0.0, 0.866, -0.5], abs=1e-3)` |
| [`test_software_renderer_draws_and_rotates_the_same_mesh`](../../tests/python/test_attitude_rotation.py#L66) | Aprobada | `not widget.grab().isNull()`<br>`after != before` |
| [`test_attitude_panel_uses_software_when_opengl_reports_failure`](../../tests/python/test_attitude_rotation.py#L88) | Aprobada | `window.attitude_stack.currentWidget() is window.software_attitude`<br>`any("renderizado por software" in warning for warning in warnings)` |

</details>

<details>
<summary>test_cesium_render (8)</summary>

| Caso | Resultado | Comprobaciones representativas |
|---|---|---|
| [`test_viewer_renders_on_demand`](../../tests/python/test_cesium_render.py#L192) | Aprobada | `r["infiniteRenderTimeChange"] is True`<br>`r["rendersPerSample"] == 1.0` |
| [`test_continuous_loop_only_runs_while_the_map_is_moved`](../../tests/python/test_cesium_render.py#L199) | Aprobada | `loop == {"start": True, "idleWhileActive": 0, "afterStart": False, "idleRenders": 1, "everyMs": 100, "onWheel": True, "afterWheel": False, "onHover": False}` |
| [`test_map_recentres_only_when_the_rocket_is_lost`](../../tests/python/test_cesium_render.py#L207) | Aprobada | `follow["corner"] == 3`<br>`follow["tracked"] == 2` |
| [`test_missing_values_are_not_shown_as_zero`](../../tests/python/test_cesium_render.py#L217) | Aprobada | `"<b>Altura:</b> —" in missing["card"] and "<b>Roll:</b> —" in missing["card"]`<br>`missing["height"] == 1` |
| [`test_rocket_card_is_in_spanish`](../../tests/python/test_cesium_render.py#L225) | Aprobada | `word in card`<br>`"Latitude" not in card and "Altitude" not in card` |
| [`test_old_samples_are_pruned`](../../tests/python/test_cesium_render.py#L232) | Aprobada | `r["samples"] <= 905 + 200 + 1`<br>`r["oldest"] >= 2000 - 905 - 200 - 1` |
| [`test_missing_tiles_are_shown_on_the_page`](../../tests/python/test_cesium_render.py#L240) | Aprobada | `tile["rendered"]`<br>`tile["consoleErrors"] == 1` |
| [`test_map_attribution_is_visible`](../../tests/python/test_cesium_render.py#L253) | Aprobada | `"OpenStreetMap contributors" in r["credit"]`<br>`"OpenMapTiles" in r["credit"]` |

</details>

<details>
<summary>test_config_contract (20)</summary>

| Caso | Resultado | Comprobaciones representativas |
|---|---|---|
| [`test_defaults_satisfy_the_schema`](../../tests/python/test_config_contract.py#L87) | Aprobada | `errors == []` |
| [`test_the_validator_detects_violations`](../../tests/python/test_config_contract.py#L93) | Aprobada | `len(errors) == 5` |
| [`test_without_configuration_the_default_matches_defaults_json[visor heredado]`](../../tests/python/test_config_contract.py#L121) | Aprobada | `not clean_environment.exists()`<br>`topic_port() == _defaults()["topic"]["port"]` |
| [`test_without_configuration_the_default_matches_defaults_json[mapa offline]`](../../tests/python/test_config_contract.py#L121) | Aprobada | `not clean_environment.exists()`<br>`topic_port() == _defaults()["topic"]["port"]` |
| [`test_viewers_read_the_file_shared_with_the_app[visor heredado]`](../../tests/python/test_config_contract.py#L126) | Aprobada | `topic_port() == 5099`<br>`topic_port() == 5100` |
| [`test_viewers_read_the_file_shared_with_the_app[mapa offline]`](../../tests/python/test_config_contract.py#L126) | Aprobada | `topic_port() == 5099`<br>`topic_port() == 5100` |
| [`test_invalid_shared_files_are_ignored[visor heredado-{ roto]`](../../tests/python/test_config_contract.py#L141) | Aprobada | `topic_port() == 5000` |
| [`test_invalid_shared_files_are_ignored[visor heredado-{"version": 2, "topic": {"port": 5099}}]`](../../tests/python/test_config_contract.py#L141) | Aprobada | `topic_port() == 5000` |
| [`test_invalid_shared_files_are_ignored[visor heredado-{"version": 1, "topic": {"port": "5099"}}]`](../../tests/python/test_config_contract.py#L141) | Aprobada | `topic_port() == 5000` |
| [`test_invalid_shared_files_are_ignored[visor heredado-{"version": 1, "topic": {"port": 0}}]`](../../tests/python/test_config_contract.py#L141) | Aprobada | `topic_port() == 5000` |
| [`test_invalid_shared_files_are_ignored[visor heredado-{"version": 1, "topic": {"port": true}}]`](../../tests/python/test_config_contract.py#L141) | Aprobada | `topic_port() == 5000` |
| [`test_invalid_shared_files_are_ignored[visor heredado-[1, 2]]`](../../tests/python/test_config_contract.py#L141) | Aprobada | `topic_port() == 5000` |
| [`test_invalid_shared_files_are_ignored[mapa offline-{ roto]`](../../tests/python/test_config_contract.py#L141) | Aprobada | `topic_port() == 5000` |
| [`test_invalid_shared_files_are_ignored[mapa offline-{"version": 2, "topic": {"port": 5099}}]`](../../tests/python/test_config_contract.py#L141) | Aprobada | `topic_port() == 5000` |
| [`test_invalid_shared_files_are_ignored[mapa offline-{"version": 1, "topic": {"port": "5099"}}]`](../../tests/python/test_config_contract.py#L141) | Aprobada | `topic_port() == 5000` |
| [`test_invalid_shared_files_are_ignored[mapa offline-{"version": 1, "topic": {"port": 0}}]`](../../tests/python/test_config_contract.py#L141) | Aprobada | `topic_port() == 5000` |
| [`test_invalid_shared_files_are_ignored[mapa offline-{"version": 1, "topic": {"port": true}}]`](../../tests/python/test_config_contract.py#L141) | Aprobada | `topic_port() == 5000` |
| [`test_invalid_shared_files_are_ignored[mapa offline-[1, 2]]`](../../tests/python/test_config_contract.py#L141) | Aprobada | `topic_port() == 5000` |
| [`test_invalid_environment_values_are_ignored[visor heredado]`](../../tests/python/test_config_contract.py#L146) | Aprobada | `topic_port() == 5099` |
| [`test_invalid_environment_values_are_ignored[mapa offline]`](../../tests/python/test_config_contract.py#L146) | Aprobada | `topic_port() == 5099` |

</details>

<details>
<summary>test_contract_v1 (23)</summary>

| Caso | Resultado | Comprobaciones representativas |
|---|---|---|
| [`test_reference_messages_cover_every_type`](../../tests/python/test_contract_v1.py#L89) | Aprobada | `{m["type"] for m in _messages()} == {"hello", "session_started", "telemetry", "heartbeat"}` |
| [`test_messages_generated_by_cpp_satisfy_the_schema[0]`](../../tests/python/test_contract_v1.py#L94) | Aprobada | `_errors(_schema(), message, _schema()) == []` |
| [`test_messages_generated_by_cpp_satisfy_the_schema[1]`](../../tests/python/test_contract_v1.py#L94) | Aprobada | `_errors(_schema(), message, _schema()) == []` |
| [`test_messages_generated_by_cpp_satisfy_the_schema[2]`](../../tests/python/test_contract_v1.py#L94) | Aprobada | `_errors(_schema(), message, _schema()) == []` |
| [`test_messages_generated_by_cpp_satisfy_the_schema[3]`](../../tests/python/test_contract_v1.py#L94) | Aprobada | `_errors(_schema(), message, _schema()) == []` |
| [`test_messages_generated_by_cpp_satisfy_the_schema[4]`](../../tests/python/test_contract_v1.py#L94) | Aprobada | `_errors(_schema(), message, _schema()) == []` |
| [`test_messages_generated_by_cpp_satisfy_the_schema[5]`](../../tests/python/test_contract_v1.py#L94) | Aprobada | `_errors(_schema(), message, _schema()) == []` |
| [`test_messages_generated_by_cpp_satisfy_the_schema[6]`](../../tests/python/test_contract_v1.py#L94) | Aprobada | `_errors(_schema(), message, _schema()) == []` |
| [`test_messages_generated_by_cpp_satisfy_the_schema[7]`](../../tests/python/test_contract_v1.py#L94) | Aprobada | `_errors(_schema(), message, _schema()) == []` |
| [`test_the_schema_rejects_broken_telemetry[<lambda>0]`](../../tests/python/test_contract_v1.py#L108) | Aprobada | `_errors(_schema(), broken, _schema()) != []` |
| [`test_the_schema_rejects_broken_telemetry[<lambda>1]`](../../tests/python/test_contract_v1.py#L108) | Aprobada | `_errors(_schema(), broken, _schema()) != []` |
| [`test_the_schema_rejects_broken_telemetry[<lambda>2]`](../../tests/python/test_contract_v1.py#L108) | Aprobada | `_errors(_schema(), broken, _schema()) != []` |
| [`test_the_schema_rejects_broken_telemetry[<lambda>3]`](../../tests/python/test_contract_v1.py#L108) | Aprobada | `_errors(_schema(), broken, _schema()) != []` |
| [`test_the_schema_rejects_broken_telemetry[<lambda>4]`](../../tests/python/test_contract_v1.py#L108) | Aprobada | `_errors(_schema(), broken, _schema()) != []` |
| [`test_the_schema_rejects_broken_telemetry[<lambda>5]`](../../tests/python/test_contract_v1.py#L108) | Aprobada | `_errors(_schema(), broken, _schema()) != []` |
| [`test_the_schema_rejects_broken_telemetry[<lambda>6]`](../../tests/python/test_contract_v1.py#L108) | Aprobada | `_errors(_schema(), broken, _schema()) != []` |
| [`test_missing_and_invalid_values_are_null_with_their_quality`](../../tests/python/test_contract_v1.py#L115) | Aprobada | `degraded["quality"]["yaw"] == "suspect" and degraded["fields"]["yaw"] == 10`<br>`degraded["t_gps"] is None` |
| [`test_reference_consumer_accepts_the_contract`](../../tests/python/test_contract_v1.py#L123) | Aprobada | `parse_v1(line)["v"] == 1` |
| [`test_reference_consumer_rejects_other_messages[4.62834567,-74.06412345,2001-02-03]`](../../tests/python/test_contract_v1.py#L135) | Aprobada | `pytest.raises(ValueError)` |
| [`test_reference_consumer_rejects_other_messages[{"v": 2, "type": "telemetry"}]`](../../tests/python/test_contract_v1.py#L135) | Aprobada | `pytest.raises(ValueError)` |
| [`test_reference_consumer_rejects_other_messages[{"v": 1, "type": "otro"}]`](../../tests/python/test_contract_v1.py#L135) | Aprobada | `pytest.raises(ValueError)` |
| [`test_reference_consumer_rejects_other_messages[{"v": 1, "type": "telemetry", "seq": 1, "fields": {}, "quality": {}}]`](../../tests/python/test_contract_v1.py#L135) | Aprobada | `pytest.raises(ValueError)` |
| [`test_reference_consumer_rejects_other_messages[[1, 2]]`](../../tests/python/test_contract_v1.py#L135) | Aprobada | `pytest.raises(ValueError)` |

</details>

<details>
<summary>test_docs (6)</summary>

| Caso | Resultado | Comprobaciones representativas |
|---|---|---|
| [`test_documents_only_cite_what_exists`](../../tests/python/test_docs.py#L24) | Aprobada | `tool("check_docs").main([]) == 0` |
| [`test_generated_documents_are_up_to_date[gen_config_doc]`](../../tests/python/test_docs.py#L29) | Aprobada | `tool(generator).main(["--check"]) == 0` |
| [`test_generated_documents_are_up_to_date[gen_design_system]`](../../tests/python/test_docs.py#L29) | Aprobada | `tool(generator).main(["--check"]) == 0` |
| [`test_generated_documents_are_up_to_date[gen_class_index]`](../../tests/python/test_docs.py#L29) | Aprobada | `tool(generator).main(["--check"]) == 0` |
| [`test_generated_documents_are_up_to_date[gen_pending]`](../../tests/python/test_docs.py#L29) | Aprobada | `tool(generator).main(["--check"]) == 0` |
| [`test_troubleshooting_covers_every_notification_source`](../../tests/python/test_docs.py#L42) | Aprobada | `len(sources) >= 7`<br>`not missing` |

</details>

<details>
<summary>test_legacy_fixtures (2)</summary>

| Caso | Resultado | Comprobaciones representativas |
|---|---|---|
| [`test_raw_fixture_has_header_and_1888_numeric_rows`](../../tests/python/test_legacy_fixtures.py#L19) | Aprobada | `len(data) == 1888`<br>`all(len(r) == 17 for r in data)` |
| [`test_processed_fixture_has_no_header_and_same_row_count`](../../tests/python/test_legacy_fixtures.py#L30) | Aprobada | `len(rows) == 1888`<br>`all(len(r) == 17 for r in rows)` |

</details>

<details>
<summary>test_legacy_viewer_tcp (11)</summary>

| Caso | Resultado | Comprobaciones representativas |
|---|---|---|
| [`test_complete_line_is_parsed_correctly`](../../tests/python/test_legacy_viewer_tcp.py#L115) | Aprobada | `harness.viewer.signals.gps_update.calls == [EXPECTED_GPS]`<br>`harness.viewer.signals.attitude_update.calls == [EXPECTED_ATTITUDE]` |
| [`test_split_at_every_byte_yields_the_exact_record`](../../tests/python/test_legacy_viewer_tcp.py#L124) | Aprobada | `harness.viewer.signals.gps_update.calls == [EXPECTED_GPS] * len(offsets)`<br>`harness.viewer.signals.attitude_update.calls == [EXPECTED_ATTITUDE] * len(offsets)` |
| [`test_worker_reconnects_after_sender_restarts`](../../tests/python/test_legacy_viewer_tcp.py#L135) | Aprobada | `statuses[0] == "conectando..."`<br>`statuses.count(f"Conectado a {harness.server.getsockname()[0]}:{harness.server.getsockname()[1]}") == 2` |
| [`test_csv_files_go_to_the_user_data_dir`](../../tests/python/test_legacy_viewer_tcp.py#L151) | Aprobada | `harness.lines_csv.read_text(encoding="utf-8").splitlines() == ["linea_tcp", TELEMETRY_LINE.strip()]`<br>`parsed == ["lat,lon,roll,pitch,yaw", "4.62834567,-74.06412345,1.5,-2.25,10.0"]` |
| [`test_blank_fields_are_not_turned_into_zero`](../../tests/python/test_legacy_viewer_tcp.py#L164) | Aprobada | `harness.viewer.signals.gps_update.calls == [EXPECTED_GPS]`<br>`harness.viewer.signals.attitude_update.calls == [EXPECTED_ATTITUDE]` |
| [`test_data_dir_defaults_to_local_app_data`](../../tests/python/test_legacy_viewer_tcp.py#L176) | Aprobada | `data_dir() == expected` |
| [`test_map_gets_position_altitude_and_attitude`](../../tests/python/test_legacy_viewer_tcp.py#L186) | Aprobada | `(payload["roll"], payload["pitch"], payload["yaw"]) == EXPECTED_ATTITUDE`<br>`"altitude" in payload` |
| [`test_map_payload_skips_empty_fields`](../../tests/python/test_legacy_viewer_tcp.py#L197) | Aprobada | `"altitude" not in payload`<br>`coordinates(payload, "latitude", "longitude") is None` |
| [`test_viewer_reads_v1_over_tcp_and_preserves_legacy_logs`](../../tests/python/test_legacy_viewer_tcp.py#L207) | Aprobada | `(harness.data_dir / "visor_tcp_v1.jsonl").read_bytes().splitlines() == [line.strip() for line in frames[:4]]`<br>`harness.lines_csv.read_text(encoding="utf-8").splitlines() == ["linea_tcp", TELEMETRY_LINE.strip()]` |
| [`test_frame_tail_cannot_be_mistaken_for_a_new_message`](../../tests/python/test_legacy_viewer_tcp.py#L222) | Aprobada | `wait_for(lambda: len(harness.viewer.signals.gps_update.calls) == 1)`<br>`harness.received_lines() == 1` |
| [`test_journal_failure_does_not_disconnect_viewer`](../../tests/python/test_legacy_viewer_tcp.py#L230) | Aprobada | `wait_for(lambda: len(harness.viewer.signals.gps_update.calls) == 2)`<br>`len(harness.warnings.calls) == 2` |

</details>

<details>
<summary>test_license (6)</summary>

| Caso | Resultado | Comprobaciones representativas |
|---|---|---|
| [`test_license_is_the_gplv3_text`](../../tests/python/test_license.py#L13) | Aprobada | `"Version 3, 29 June 2007" in text`<br>`"END OF TERMS AND CONDITIONS" in text` |
| [`test_package_installs_and_shows_the_license`](../../tests/python/test_license.py#L20) | Aprobada | `"CPACK_RESOURCE_FILE_LICENSE" in cmake`<br>`not re.search(r"^set\(CPACK_INNOSETUP_IGNORE_LICENSE_PAGE ON\)", cmake, re.M)` |
| [`test_version_and_executable_name`](../../tests/python/test_license.py#L27) | Aprobada | `re.search(r"^project\(BUHO_CURRU VERSION 2\.0\.0 ", cmake, re.M)`<br>`"qt_add_executable(XAE_003_Telemetry " in cmake` |
| [`test_readme_states_the_license`](../../tests/python/test_license.py#L33) | Aprobada | `"GPL-3.0-or-later" in readme`<br>`"Semillero XavierianAerospace" in readme` |
| [`test_packaging_script_uses_the_package_name`](../../tests/python/test_license.py#L39) | Aprobada | `f'set(CPACK_PACKAGE_FILE_NAME "{base}-${{PROJECT_VERSION}}-win64")' in cmake`<br>`"BUHO_CURRU-" not in ps1` |
| [`test_signing_is_optional_and_never_takes_the_password_as_a_parameter`](../../tests/python/test_license.py#L49) | Aprobada | `"$env:BUHO_SIGN_PFX_PASSWORD" in ps1`<br>`"Password" not in params` |

</details>

<details>
<summary>test_map_child_job (3)</summary>

| Caso | Resultado | Comprobaciones representativas |
|---|---|---|
| [`test_grandchild_dies_when_the_map_server_is_killed`](../../tests/python/test_map_child_job.py#L108) | Aprobada | `not run_server_and_kill_it('ns["popen_bound_to_this_process"]')` |
| [`test_control_plain_popen_leaves_the_grandchild_alive`](../../tests/python/test_map_child_job.py#L112) | Aprobada | `run_server_and_kill_it("subprocess.Popen")` |
| [`test_tileserver_uses_the_bound_launcher`](../../tests/python/test_map_child_job.py#L117) | Aprobada | `"process = popen_bound_to_this_process(" in source` |

</details>

<details>
<summary>test_map_launch_security (10)</summary>

| Caso | Resultado | Comprobaciones representativas |
|---|---|---|
| [`test_configured_binary_wins`](../../tests/python/test_map_launch_security.py#L32) | Aprobada | `main.resolve_tileserver_command() == [str(exact)]` |
| [`test_user_npm_folder_before_path`](../../tests/python/test_map_launch_security.py#L40) | Aprobada | `main.resolve_tileserver_command() == [str(installed)]` |
| [`test_ps1_on_path_is_never_run_with_bypass`](../../tests/python/test_map_launch_security.py#L47) | Aprobada | `pytest.raises(FileNotFoundError)` |
| [`test_ps1_from_npm_folder_runs_without_profile`](../../tests/python/test_map_launch_security.py#L58) | Aprobada | `command[-1] == str(script)`<br>`"-NoProfile" in command and "Bypass" in command` |
| [`test_npx_never_downloads`](../../tests/python/test_map_launch_security.py#L67) | Aprobada | `main.resolve_tileserver_command() == [str(npx), "--no", "tileserver-gl"]` |
| [`test_existing_listener_is_not_reused`](../../tests/python/test_map_launch_security.py#L73) | Aprobada | `pytest.raises(RuntimeError, match="puerto de TileServer-GL está ocupado")` |
| [`test_vector_map_binds_http_only_after_tiles_are_ready[True]`](../../tests/python/test_map_launch_security.py#L80) | Aprobada | `pytest.raises(SystemExit, match="1")`<br>`events == (["tiles", "http", tiles] if tiles_start else ["tiles", None])` |
| [`test_vector_map_binds_http_only_after_tiles_are_ready[False]`](../../tests/python/test_map_launch_security.py#L80) | Aprobada | `pytest.raises(SystemExit, match="1")`<br>`events == (["tiles", "http", tiles] if tiles_start else ["tiles", None])` |
| [`test_health_is_read_only_after_child_announces_its_port[9052]`](../../tests/python/test_map_launch_security.py#L110) | Aprobada | `pytest.raises(TimeoutError)`<br>`not requested` |
| [`test_health_is_read_only_after_child_announces_its_port[9053]`](../../tests/python/test_map_launch_security.py#L110) | Aprobada | `pytest.raises(TimeoutError)`<br>`not requested` |

</details>

<details>
<summary>test_map_server_routes (6)</summary>

| Caso | Resultado | Comprobaciones representativas |
|---|---|---|
| [`test_index_injects_tileserver_url`](../../tests/python/test_map_server_routes.py#L36) | Aprobada | `f'"{TILESERVER_DEFAULT}"'.encode() in response.data`<br>`b'<script src="/static/Cesium/Cesium.js"></script>' in response.data` |
| [`test_tile_route_redirects_to_local_tileserver`](../../tests/python/test_map_server_routes.py#L43) | Aprobada | `response.status_code == 302`<br>`response.headers["Location"] == f"{TILESERVER_DEFAULT}/3/2/1.png"` |
| [`test_cesium_is_served_from_the_repository`](../../tests/python/test_map_server_routes.py#L49) | Aprobada | `response.status_code == 200`<br>`len(response.data) > 1_000_000` |
| [`test_path_traversal_is_rejected[/static/Cesium/../script.js]`](../../tests/python/test_map_server_routes.py#L60) | Aprobada | `client.get(url).status_code == 404` |
| [`test_path_traversal_is_rejected[/static/Cesium/..%2F..%2Ftemplates%2Findex.html]`](../../tests/python/test_map_server_routes.py#L60) | Aprobada | `client.get(url).status_code == 404` |
| [`test_headless_raster_mbtiles_serves_xyz_without_tileserver`](../../tests/python/test_map_server_routes.py#L64) | Aprobada | `response.headers.get_content_type() == "image/png"`<br>`response.read() == image` |

</details>

<details>
<summary>test_packaging_tools (14)</summary>

| Caso | Resultado | Comprobaciones representativas |
|---|---|---|
| [`test_lock_lists_every_download_with_its_hash`](../../tests/python/test_packaging_tools.py#L28) | Aprobada | `lock.main([str(wheels), "--source", "req.txt", "--out", str(out)]) == 0`<br>`lines == [ f"flask==3.1.3 --hash=sha256:{sha(b'flask')}", f"markupsafe==3.0.4 --hash=sha256:{sha(b'ms')}", f"proxy-tools==0.1.0 --hash=sha256:{sha(b'sdist')}", ]` |
| [`test_lock_rejects_two_versions_and_unknown_files`](../../tests/python/test_packaging_tools.py#L48) | Aprobada | `pytest.raises(SystemExit, match="Dos versiones")`<br>`pytest.raises(SystemExit, match="no reconocido")` |
| [`test_sbom_inventories_components_licenses_and_files`](../../tests/python/test_packaging_tools.py#L89) | Aprobada | `"licenses/sbom.cdx.json" not in comps`<br>`"cesium" not in comps` |
| [`test_executables_and_installer_use_the_xae_icon`](../../tests/python/test_packaging_tools.py#L111) | Aprobada | `{16, 32, 48, 256} <= sizes`<br>`"logo_xae.ico" in (ROOT / path).read_text(encoding="utf-8")` |
| [`test_sbom_and_notices_cover_cesium`](../../tests/python/test_packaging_tools.py#L122) | Aprobada | `"CesiumJS" in included and "CesiumJS" not in excluded`<br>`not (source / "index.js").exists() and not (source / "index.cjs").exists()` |
| [`test_sbom_is_deterministic_and_dated_by_source_date_epoch`](../../tests/python/test_packaging_tools.py#L141) | Aprobada | `a.read_bytes() == b.read_bytes()`<br>`dated["metadata"]["timestamp"] == "2025-12-02T00:00:00Z"` |
| [`test_sbom_without_viewer_ignores_the_lock`](../../tests/python/test_packaging_tools.py#L152) | Aprobada | `"numpy" not in {c["name"] for c in bom["components"]}` |
| [`test_package_preset_is_reproducible_and_without_source_paths`](../../tests/python/test_packaging_tools.py#L160) | Aprobada | `pkg["cacheVariables"]["BUHO_VIDEO_BACKEND"] == "CLI"`<br>`{"win-package", "ci-package"} <= names` |
| [`test_sandbox_verify_never_reads_a_failure_as_success`](../../tests/python/test_packaging_tools.py#L171) | Aprobada | `"RESULTADO: correcto" in text`<br>`"<Networking>Disable</Networking>" in text` |
| [`test_verify_install_survives_an_account_without_start_menu`](../../tests/python/test_packaging_tools.py#L181) | Aprobada | `'if ($programs)' in text`<br>`'Join-Path ([Environment]::GetFolderPath("Programs"))' not in text` |
| [`test_ui_check_presses_the_real_controls`](../../tests/python/test_packaging_tools.py#L188) | Aprobada | `"RESULTADO: correcto" in ui and "exit $(if ($ok)" in ui`<br>`"Failed to load opengl32sw" in ui` |
| [`test_sandbox_ui_mode_checks_smart_app_control_first`](../../tests/python/test_packaging_tools.py#L201) | Aprobada | `"-r ExistingLogin" in text and "verify_ui.ps1" in text`<br>`"sac_check.ps1" in text and "BLOQUEADO" in text` |
| [`test_upgrade_removes_what_the_previous_version_left`](../../tests/python/test_packaging_tools.py#L208) | Aprobada | `target in iss`<br>`"{localappdata}" not in iss and "{userappdata}" not in iss` |
| [`test_package_includes_the_map_server`](../../tests/python/test_packaging_tools.py#L219) | Aprobada | `excluded in cmake`<br>`'filePath("PyWindow/main.py")' in (ROOT / "Source_Files" / "ExternalViewers.cpp").read_text(encoding="utf-8")` |

</details>

<details>
<summary>test_pywindow_telemetry (8)</summary>

| Caso | Resultado | Comprobaciones representativas |
|---|---|---|
| [`test_split_line_is_reassembled_into_one_record`](../../tests/python/test_pywindow_telemetry.py#L82) | Aprobada | `(record["roll"], record["pitch"], record["yaw"]) == (1.5, -2.25, 10.0)`<br>`(record["pressure"], record["temperature"]) == (752.0, 18.0)` |
| [`test_worker_reconnects_after_sender_closes`](../../tests/python/test_pywindow_telemetry.py#L99) | Aprobada | `window.received.wait(5)`<br>`window.payloads[0]["latitude"] == 4.62834567` |
| [`test_standalone_map_resets_and_receives_v1`](../../tests/python/test_pywindow_telemetry.py#L110) | Aprobada | `window.resets == 1`<br>`window.payloads[0]["altitude"] == 0` |
| [`test_frame_with_15_fields_has_no_pressure`](../../tests/python/test_pywindow_telemetry.py#L121) | Aprobada | `record["altitude"] == 123.45`<br>`"pressure" not in record and "temperature" not in record` |
| [`test_short_or_corrupt_frames_have_no_valid_position[4.62834567,-74.06412345,2026-11-20]`](../../tests/python/test_pywindow_telemetry.py#L133) | Aprobada | `payload is None or coordinates(payload, "latitude", "longitude") is None` |
| [`test_short_or_corrupt_frames_have_no_valid_position[line1]`](../../tests/python/test_pywindow_telemetry.py#L133) | Aprobada | `payload is None or coordinates(payload, "latitude", "longitude") is None` |
| [`test_short_or_corrupt_frames_have_no_valid_position[]`](../../tests/python/test_pywindow_telemetry.py#L133) | Aprobada | `payload is None or coordinates(payload, "latitude", "longitude") is None` |
| [`test_prefix_before_first_comma_is_stripped`](../../tests/python/test_pywindow_telemetry.py#L138) | Aprobada | `record["latitude"] == 4.62834567`<br>`record["utc_time"] == "15:00:00.000"` |

</details>

<details>
<summary>test_session_schema (28)</summary>

| Caso | Resultado | Comprobaciones representativas |
|---|---|---|
| [`test_reference_sessions_satisfy_the_schemas[live]`](../../tests/python/test_session_schema.py#L59) | Aprobada | `errors == []`<br>`warnings == []` |
| [`test_reference_sessions_satisfy_the_schemas[reprocessed]`](../../tests/python/test_session_schema.py#L59) | Aprobada | `errors == []`<br>`warnings == []` |
| [`test_reference_sessions_satisfy_the_schemas[converted]`](../../tests/python/test_session_schema.py#L59) | Aprobada | `errors == []`<br>`warnings == []` |
| [`test_reference_session_covers_every_status_reason_and_event`](../../tests/python/test_session_schema.py#L65) | Aprobada | `f":{reason}" in quality`<br>`{e["type"] for e in events} == {ref["$ref"].split("/")[-1] for ref in schema["oneOf"]}` |
| [`test_samples_header_is_the_schema`](../../tests/python/test_session_schema.py#L77) | Aprobada | `header == [f["name"] for f in schema["fields"]]` |
| [`test_flag_columns_use_the_field_names_of_samples_csv`](../../tests/python/test_session_schema.py#L83) | Aprobada | `name in pattern`<br>`reason in quality` |
| [`test_rules_in_the_manifest_satisfy_the_config_schema`](../../tests/python/test_session_schema.py#L98) | Aprobada | `quality["rules"] == defaults["quality"]`<br>`vs.rules_sha256(quality["rules"]) == quality["sha256"]` |
| [`test_the_validator_detects[seq repetido]`](../../tests/python/test_session_schema.py#L181) | Aprobada | `errors` |
| [`test_the_validator_detects[n\xfamero ilegible]`](../../tests/python/test_session_schema.py#L181) | Aprobada | `errors` |
| [`test_the_validator_detects[entero con decimales]`](../../tests/python/test_session_schema.py#L181) | Aprobada | `errors` |
| [`test_the_validator_detects[campo desconocido en invalid]`](../../tests/python/test_session_schema.py#L181) | Aprobada | `errors` |
| [`test_the_validator_detects[motivo desconocido]`](../../tests/python/test_session_schema.py#L181) | Aprobada | `errors` |
| [`test_the_validator_detects[hora mal escrita]`](../../tests/python/test_session_schema.py#L181) | Aprobada | `errors` |
| [`test_the_validator_detects[estado de raw.log desconocido]`](../../tests/python/test_session_schema.py#L181) | Aprobada | `errors` |
| [`test_the_validator_detects[byte sin escapar en raw.log]`](../../tests/python/test_session_schema.py#L181) | Aprobada | `errors` |
| [`test_the_validator_detects[manifiesto sin operador]`](../../tests/python/test_session_schema.py#L181) | Aprobada | `errors` |
| [`test_the_validator_detects[clave de m\xe1s en el manifiesto]`](../../tests/python/test_session_schema.py#L181) | Aprobada | `errors` |
| [`test_the_validator_detects[recuento de muestras]`](../../tests/python/test_session_schema.py#L181) | Aprobada | `errors` |
| [`test_the_validator_detects[recuento por estado]`](../../tests/python/test_session_schema.py#L181) | Aprobada | `errors` |
| [`test_the_validator_detects[hash de las reglas]`](../../tests/python/test_session_schema.py#L181) | Aprobada | `errors` |
| [`test_the_validator_detects[identificador mal formado]`](../../tests/python/test_session_schema.py#L181) | Aprobada | `errors` |
| [`test_the_validator_detects[evento desconocido]`](../../tests/python/test_session_schema.py#L181) | Aprobada | `errors` |
| [`test_the_validator_detects[evento sin su dato]`](../../tests/python/test_session_schema.py#L181) | Aprobada | `errors` |
| [`test_the_validator_detects[evento fuera de orden]`](../../tests/python/test_session_schema.py#L181) | Aprobada | `errors` |
| [`test_the_validator_detects[falta raw.log]`](../../tests/python/test_session_schema.py#L181) | Aprobada | `errors` |
| [`test_open_session_is_a_warning_not_an_error`](../../tests/python/test_session_schema.py#L187) | Aprobada | `errors == []`<br>`any("state = open" in w for w in warnings)` |
| [`test_samples_without_quality_column_are_accepted_with_a_warning`](../../tests/python/test_session_schema.py#L194) | Aprobada | `errors == []`<br>`any("quality" in w for w in warnings)` |
| [`test_command_line`](../../tests/python/test_session_schema.py#L202) | Aprobada | `bad.returncode == 1`<br>`"repetido" in bad.stdout` |

</details>

<details>
<summary>test_tools (10)</summary>

| Caso | Resultado | Comprobaciones representativas |
|---|---|---|
| [`test_simulator_reproduces_original_trajectory`](../../tests/python/test_tools.py#L29) | Aprobada | `lines[0].split(",")[7:10] == ["0.00", "0.00", "90.00"]`<br>`fixture_first.split(",")[:2] == ["4.65", "-69.1"]` |
| [`test_simulator_is_reproducible_with_seed`](../../tests/python/test_tools.py#L40) | Aprobada | `a == b` |
| [`test_simulator_radius_and_climb`](../../tests/python/test_tools.py#L46) | Aprobada | `float(small[0][1]) == pytest.approx(-74.095)`<br>`[c - n for c, n in zip(climb, noise)] == pytest.approx([0.0, 8.0, 16.0, 24.0], abs=0.02)` |
| [`test_webcam_tool_sends_one_encode_to_every_camera_port`](../../tests/python/test_tools.py#L63) | Aprobada | `cmd[cmd.index("-f", cmd.index("libx264")) + 1] == "tee"`<br>`cmd[-1] == "[f=mpegts]udp://127.0.0.1:5600?pkt_size=1316&#124;[f=mpegts]udp://127.0.0.1:5601?pkt_size=1316"` |
| [`test_webcam_tool_reads_the_camera_list`](../../tests/python/test_tools.py#L71) | Aprobada | `webcam.parse_dshow_devices(out) == ["Integrated Camera"]` |
| [`test_simulator_frames_are_accepted_by_map_parser`](../../tests/python/test_tools.py#L81) | Aprobada | `kind == "telemetry"`<br>`record is not None and "pressure" not in record` |
| [`test_mock_server_and_subscriber_roundtrip`](../../tests/python/test_tools.py#L88) | Aprobada | `lats == pytest.approx([4.6286, 4.6287, 4.6288])`<br>`all(len(line.split(",")) == 15 for line in lines)` |
| [`test_subscriber_reassembles_split_lines`](../../tests/python/test_tools.py#L103) | Aprobada | `subscriber.collect(host, port) == [payload.decode().strip()]` |
| [`test_orbital_mission_goes_round_twice_and_lands_where_it_took_off`](../../tests/python/test_tools.py#L119) | Aprobada | `all(-90 <= float(r[0]) <= 90 and -180 <= float(r[1]) <= 180 for r in rows)`<br>`min(float(r[0]) for r in rows) < -50` |
| [`test_orbital_profile_only_relaxes_known_quality_keys`](../../tests/python/test_tools.py#L139) | Aprobada | `kind(value) == kind(fields[name][key])`<br>`profile["quality"]["fields"]["alt_rel_m"]["range"][1] >= 400000` |

</details>

<details>
<summary>test_viewer_exit (3)</summary>

| Caso | Resultado | Comprobaciones representativas |
|---|---|---|
| [`test_exit_code_and_pending_output_survive`](../../tests/python/test_viewer_exit.py#L31) | Aprobada | `result.returncode == 0`<br>`result.stdout == "salida pendiente"` |
| [`test_a_failure_code_is_kept`](../../tests/python/test_viewer_exit.py#L37) | Aprobada | `run_exit(3).returncode == 3` |
| [`test_viewer_window_is_not_deleted_inside_the_event_loop`](../../tests/python/test_viewer_exit.py#L41) | Aprobada | `"WA_DeleteOnClose, True" not in source`<br>`"_exit_without_teardown(code)" in source` |

</details>

<details>
<summary>test_viewer_freeze (4)</summary>

| Caso | Resultado | Comprobaciones representativas |
|---|---|---|
| [`test_hook_lets_qt_find_the_software_opengl_through_path`](../../tests/python/test_viewer_freeze.py#L23) | Aprobada | `parts[0] == system`<br>`parts[-1] == str(dll.parent)` |
| [`test_hook_never_sets_qt_opengl_dll`](../../tests/python/test_viewer_freeze.py#L34) | Aprobada | `"QT_OPENGL_DLL" not in os.environ`<br>`"QT_OPENGL_DLL\"" not in HOOK.read_text(encoding="utf-8").replace("# ", "")` |
| [`test_hook_does_nothing_without_the_dll`](../../tests/python/test_viewer_freeze.py#L44) | Aprobada | `os.environ["PATH"] == "x"` |
| [`test_spec_uses_the_hook`](../../tests/python/test_viewer_freeze.py#L50) | Aprobada | `"rthook_opengl32sw.py" in spec` |

</details>

<details>
<summary>test_viewer_resources (4)</summary>

| Caso | Resultado | Comprobaciones representativas |
|---|---|---|
| [`test_stl_next_to_the_program_when_not_in_the_working_directory`](../../tests/python/test_viewer_resources.py#L11) | Aprobada | `found is not None`<br>`Path(found) == (REPO / "Source_Py" / "CoheteGUI.STL").resolve()` |
| [`test_working_directory_first_as_before`](../../tests/python/test_viewer_resources.py#L19) | Aprobada | `Path(viewer.default_stl_path()).resolve() == (tmp_path / "CoheteGUI.STL").resolve()` |
| [`test_frozen_viewer_uses_its_bundled_model`](../../tests/python/test_viewer_resources.py#L25) | Aprobada | `Path(viewer.default_stl_path()) == bundle / "CoheteGUI.STL"` |
| [`test_missing_model_is_none`](../../tests/python/test_viewer_resources.py#L34) | Aprobada | `viewer.default_stl_path("no-existe.STL") is None` |

</details>

<details>
<summary>test_viewer_security (4)</summary>

| Caso | Resultado | Comprobaciones representativas |
|---|---|---|
| [`test_viewer_has_no_2d_map_and_loads_nothing_from_the_internet`](../../tests/python/test_viewer_security.py#L24) | Aprobada | `banned not in code`<br>`"BUHO_MAP_URL" in source` |
| [`test_legacy_viewer_does_not_enable_risky_webengine_settings`](../../tests/python/test_viewer_security.py#L35) | Aprobada | `not re.search(rf"WebAttribute\.{attribute},\s*True\)", source)`<br>`"setHttpUserAgent" not in source` |
| [`test_pywindow_viewer_keeps_the_chromium_sandbox`](../../tests/python/test_viewer_security.py#L43) | Aprobada | `"--enable-unsafe-webgl" not in source`<br>`not re.search(r"^\s*from PyQt6\.QtWebEngine", source, re.MULTILINE)` |
| [`test_map_server_requires_waitress`](../../tests/python/test_viewer_security.py#L50) | Aprobada | `pytest.raises(RuntimeError, match="Falta Waitress")`<br>`not calls` |

</details>
