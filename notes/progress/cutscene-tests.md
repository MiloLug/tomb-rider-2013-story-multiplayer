# Cutscene tests

Every scene of the game, played once by `tests/ingame/campaign/camp.py` as the simulated friend's scene.
Automatic: the self-test's checks. Pictures: two picture readers. What was seen: [cutscene-oddities.md](../dev-context/cutscene-oddities.md).
"not sent": the story sets wounds, clothes, pieces, picture or effects before many scenes, and the friend sent none. The two scenes without actors (den_prologue_drag, radiotower2) have no row. The row's automatic result does not include the run's bone check: bone failures are in entries 17, 22 and 32 of the oddity list, mostly not tied to a scene.

| Scene | Name | Level | Actors | Frames | Script state | Run | Automatic | Pictures |
|---|---|---|---|---|---|---|---|---|
| 1:0 | ac_boneaxe | ac_bunker | 3 | 451 | not sent | 20261226-020009 | pass, own-places 1 | unsure: #11 |
| 2:0 | ac_bowcollect | ac_forest | 2 | 489 | not sent | 20261226-020009 | FAIL line 105, until: scene is 0.0, wanted = 1.0 | - |
| 2:1 | bunker_peek | ac_forest | 1 | 478 | not sent | 20261226-020730 | pass | ok |
| 2:2 | supplies | ac_forest | 2 | 1972 | not sent | 20261226-020730 | pass | unsure: #12 |
| 2:3 | skinning_the_first_deer | ac_forest | 3 | 1393 | not sent | 20261226-020730 | FAIL line 49, until: scene is 0.0, wanted = 1.0 | - |
| 2:4 | meettheendurance_a | ac_forest | 4 | 3261 | not sent | 20261226-021254 | FAIL line 18, until: the scene stands among the wrong level pieces | ok |
| 2:5 | meettheendurance_b | ac_forest | 4 | 599 | not sent | 20261226-021620 | FAIL line 18, until: the scene stands among the wrong level pieces | unsure: #18 |
| 3:0 | ac_clearing_the_path | ac_main | 3 | 286 | not sent | 20261226-021944 | FAIL line 18, until: the scene stands among the wrong level pieces | ok |
| 3:1 | ac_wolf_seize | ac_main | 2 | 145 | not sent | 20261226-022311 | pass | ok |
| 3:2 | survivorspart1 | ac_main | 7 | 4462 | not sent | 20261226-022311 | FAIL line 34, until: the scene stands among the wrong level pieces | ok |
| 3:3 | survivorspart2 | ac_main | 11 | 2878 | not sent | 20261226-022657 | FAIL bones, actor 1593: 38 of 182 off | unsure: #19 |
| 3:4 | shoptalk1 | ac_main | 2 | 1577 | not sent | 20261226-022657 | pass | unsure: #20 |
| 5:0 | den_ascent_vista | oceanvista | 2 | 1281 | not sent | 20261226-035429 | pass | ok |
| 5:1 | signs_of_life_rl | oceanvista | 4 | 869 | not sent | 20261226-035429 | FAIL line 69, until: scene is 0.0, wanted = 1.0 | - |
| 5:2 | tree_lean | oceanvista | 1 | 270 | not sent | 20261226-040004 | FAIL line 18, until: the scene stands among the wrong level pieces | - |
| 5:3 | ac_cliffhanger_wingbreak | oceanvista | 2 | 358 | not sent | 20261226-040329 | pass | ok |
| 5:4 | bomber_attach | oceanvista | 1 | 440 | not sent | 20261226-040329 | FAIL line 32, friend-scene: the level pieces of the scene are not known | - |
| 6:0 | whitmanstest | connector_acmain_to_mountainclimb_a | 14 | 2161 | not sent | 20261226-032003 | pass | odd: #23 |
| 8:0 | den_mortalwound_heal | survival_den97 | 1 | 1211 | not sent | 20261226-052655 | pass | ok |
| 8:1 | den_prologue_hoist | survival_den97 | 1 | 531 | not sent | 20261226-052655 | pass | unsure: #43 |
| 9:0 | repairingtheboat | bh_beach_hub | 9 | 2018 | not sent | 20261226-022657 | pass | ok |
| 9:1 | causeforconcern | bh_beach_hub | 10 | 4187 | not sent | 20261226-022657 | FAIL line 71, until: the scene stands among the wrong level pieces | unsure: #20 |
| 9:2 | thegreatdebate | bh_beach_hub | 5 | 3072 | not sent | 20261226-023707 | pass | ok |
| 9:3 | worldbackhome | bh_beach_hub | 17 | 3670 | not sent | 20261226-023707 | pass | ok |
| 9:4 | reyes_injury | bh_beach_hub | 5 | 310 | not sent | 20261226-023707 | FAIL line 49, until: scene is 0.0, wanted = 1.0 | - |
| 9:5 | bh_turret_fight_outro | bh_beach_hub | 4 | 581 | not sent | 20261226-024531 | FAIL line 17, until: scene is 0.0, wanted = 1.0 | - |
| 11:0 | secretentrance | ptboat_cine | 5 | 1953 | not sent | 20261226-040706 | pass | ok |
| 11:1 | uptheriver | ptboat_cine | 4 | 999 | not sent | 20261226-040706 | FAIL line 33, until: scene is 0.0, wanted = 1.0 | ok |
| 17:0 | uboat_a | sb_05 | 6 | 991 | not sent | 20261226-044457 | pass | unsure: #35 |
| 17:1 | uboat_b | sb_05 | 2 | 141 | not sent | 20261226-044457 | pass | odd: #36 |
| 23:0 | bi_puzzle_escape | bi_puzzle | 2 | 161 | not sent | 20261226-025716 | pass | ok |
| 23:1 | breakout | bi_puzzle | 4 | 1593 | not sent | 20261226-025716 | pass | ok |
| 26:0 | water_emerge | bi_ceremony | 1 | 651 | not sent | 20261226-024934 | pass | ok |
| 26:1 | theone | bi_ceremony | 14 | 4981 | not sent | 20261226-024934 | pass | ok |
| 26:2 | bi_ceremony | bi_ceremony | 3 | 390 | not sent | 20261226-024934 | FAIL line 49, own script played it first, then not started (#16) | ok |
| 27:0 | village_1 | vh_main | 6 | 3869 | not sent | 20261226-055544 | pass | ok |
| 27:1 | village_2_a | vh_main | 3 | 669 | not sent | 20261226-055544 | FAIL line 152, wait: Lara died | - |
| 27:2 | village_2_b | vh_main | 3 | 3760 | not sent | 20261226-060653 | pass | ok |
| 27:3 | waterfall_big_moment | vh_main | 1 | 235 | not sent | 20261226-060653 | pass | odd: #24 |
| 27:4 | rope_crossing | vh_main | 2 | 75 | not sent | 20261226-060653 | pass | odd: #24 |
| 27:5 | rope_crossing_climb_up | vh_main | 1 | 343 | not sent | 20261226-060653 | pass | odd: #24 |
| 27:6 | capturedb | vh_main | 1 | 1375 | not sent | 20261226-060653 | pass | ok |
| 27:7 | distresscall | vh_main | 3 | 1959 | not sent | 20261226-060653 | pass | ok |
| 27:8 | capturedb_e3_edit | vh_main | 2 | 420 | not sent | 20261226-060653 | FAIL line 113, until: scene is 0.0, wanted = 1.0 | - |
| 32:0 | transformation | ch_cine_transformation | 5 | 3041 | not sent | 20261226-025716 | FAIL line 55, until: the scene stands among the wrong level pieces | ok |
| 33:0 | qt_bossfight_dualpistols | qt_the_ritual | 4 | 240 | not sent | 20261226-041245 | pass | ok |
| 33:1 | qt_bossfight_duapistols_fail | qt_the_ritual | 5 | 77 | not sent | 20261226-041245 | pass | ok |
| 33:2 | qt_bossfight_intro | qt_the_ritual | 4 | 368 | not sent | 20261226-041245 | pass | ok |
| 33:3 | qt_bossfight_pickaxe_remove_fail | qt_the_ritual | 2 | 201 | not sent | 20261226-041245 | pass | unsure: #39 |
| 33:4 | qt_bossfight_recover | qt_the_ritual | 4 | 245 | not sent | 20261226-041245 | pass | ok |
| 33:5 | qt_bossfight_stumblepistol | qt_the_ritual | 6 | 721 | partly sent | 20261226-041245 | pass | odd: #37 #38 |
| 33:6 | qt_bossfight_outro | qt_the_ritual | 4 | 336 | not sent | 20261226-041245 | pass | ok |
| 33:7 | qt_bossfight_queen_impale | qt_the_ritual | 4 | 781 | not sent | 20261226-041245 | pass | ok |
| 33:8 | killingsam | qt_the_ritual | 4 | 1736 | not sent | 20261226-041245 | FAIL line 189, until: the scene stands among the wrong level pieces | ok |
| 33:9 | theritual | qt_the_ritual | 7 | 1071 | not sent | 20261226-042252 | pass | ok |
| 33:10 | qt_bridge_fall | qt_the_ritual | 4 | 24 | not sent | 20261226-042252 | pass | unsure: #41 |
| 33:11 | stalkerfightintro | qt_the_ritual | 18 | 876 | not sent | 20261226-042252 | pass | ok |
| 34:0 | shipend | shipendcinematic | 2 | 180 | not sent | 20261226-051557 | FAIL line 85, until: scene is 0.0, wanted = 1.0 | - |
| 34:1 | tombraider | shipendcinematic | 8 | 1726 | not sent | 20261226-052333 | FAIL line 18, until: the scene stands among the wrong level pieces | - |
| 37:0 | tomb_entrance_ | chasm_entrance | 17 | 1326 | not sent | 20261226-030653 | pass | ok |
| 37:1 | whitmansdemise | chasm_entrance | 10 | 2440 | not sent | 20261226-030653 | FAIL line 103, until: the scene stands among the wrong level pieces | ok |
| 38:0 | soldier_introduction | chasm_bridge | 2 | 24 | not sent | 20261226-030247 | FAIL line 17, until: scene is 0.0, wanted = 1.0 | - |
| 38:1 | bridge_platform_oni_intro | chasm_bridge | 13 | 717 | not sent | 20261226-030653 | pass | ok |
| 38:2 | chasm_column_explosion | chasm_bridge | 9 | 401 | not sent | 20261226-030653 | pass | ok |
| 38:3 | chasm_corpseroom | chasm_bridge | 1 | 346 | not sent | 20261226-030653 | pass | ok |
| 38:4 | chasm_end | chasm_bridge | 5 | 746 | not sent | 20261226-030653 | pass | odd: #23 |
| 44:0 | ma_monastery_int_stalker_crawl | ma_monastery_interior | 3 | 705 | not sent | 20261226-033831 | pass | ok |
| 44:1 | ma_monastery_int_stalker_crawl_fail | ma_monastery_interior | 3 | 131 | not sent | 20261226-033831 | pass | unsure: #27 |
| 46:0 | skin_of_her_teeth | mb_readyroom | 7 | 367 | not sent | 20261226-035429 | pass | ok |
| 46:1 | mb_readyroom_spotted | mb_readyroom | 3 | 61 | not sent | 20261226-035429 | pass | ok |
| 47:0 | chaosbeach | cine_chaos_beach | 7 | 1576 | not sent | 20261226-031458 | pass | ok |
| 47:1 | chaosbeach_test2 | cine_chaos_beach | 7 | 1642 | not sent | 20261226-031458 | FAIL line 33, until: scene is 0.0, wanted = 1.0 | - |
| 48:0 | alexpinneddown | sb_20 | 16 | 2468 | partly sent | 20261226-044457 | FAIL line 113, until: the scene stands among the wrong level pieces | odd: #34 |
| 49:0 | archer_intro | mountain_climb | 5 | 674 | partly sent | 20261226-015632 | pass | ok |
| 49:1 | mountainclimb_chaos | mountain_climb | 10 | 1135 | partly sent | 20261226-020009 | pass | odd: #10 |
| 49:2 | firstblood2 | mountain_climb | 4 | 1389 | partly sent | 20261226-020009 | pass | ok |
| 49:3 | bad_scavenger | mountain_climb | 6 | 398 | not sent | 20261226-020009 | pass, own-places 1 | odd: #9 |
| 49:4 | molotov_house | mountain_climb | 8 | 701 | not sent | 20261226-020009 | pass, own-places 1 | unsure: #13 |
| 49:5 | firstblood2_e3edit | mountain_climb | 6 | 1321 | not sent | 20261226-062607 | expected: the level was left (main menu) | ok |
| 51:0 | waterfall_moment | vh_chasm_to_hub_connector | 1 | 238 | not sent | 20261226-055544 | pass | unsure: #45 |
| 51:1 | captureda | vh_chasm_to_hub_connector | 1 | 2166 | not sent | 20261226-055544 | pass | unsure: #48 |
| 52:0 | cliffs_pilot_death | cliffs_of_insanity | 7 | 652 | not sent | 20261226-032003 | pass | unsure: #25 |
| 53:0 | communicationsconsole | ww2sos_map_room | 3 | 1985 | not sent | 20261226-061604 | FAIL line 182, until: the scene stands among the wrong level pieces | unsure: #46 |
| 54:0 | crew_memories_parta | ww2_sos_01 | 2 | 584 | not sent | 20261226-061604 | pass | ok |
| 54:1 | crew_memories_partb | ww2_sos_01 | 2 | 147 | not sent | 20261226-061604 | pass | ok |
| 55:0 | crossingpaths | qt_scale_the_ziggurat | 5 | 1668 | not sent | 20261226-041245 | pass | ok |
| 57:0 | ww2_sos4_rememberalamo | ww2sos_04 | 6 | 330 | not sent | 20261226-061604 | pass | ok |
| 57:2 | crowsnest | ww2sos_04 | 3 | 1473 | not sent | 20261226-061604 | pass | ok |
| 57:3 | thesos_demo | ww2sos_04 | 3 | 1611 | not sent | 20261226-061604 | pass | ok |
| 57:4 | thesos | ww2sos_04 | 3 | 1905 | not sent | 20261226-061604 | pass | odd: #24 |
| 58:0 | den_puzzle_blast | survival_den_puzzleroom | 1 | 201 | not sent | 20261226-052655 | pass | ok |
| 59:0 | descent_bomber_sequence | de_descent_to_scav_hub_connector | 4 | 685 | not sent | 20261226-032003 | pass | odd: #24 |
| 59:1 | infection | de_descent_to_scav_hub_connector | 1 | 1092 | not sent | 20261226-032003 | FAIL line 74, until: the scene stands among the wrong level pieces | ok |
| 59:2 | infection_e3 | de_descent_to_scav_hub_connector | 1 | 751 | not sent | 20261226-032651 | FAIL line 18, until: the scene stands among the wrong level pieces | - |
| 60:0 | entergondola | tb_skub_to_kick_the_bucket | 2 | 641 | not sent | 20261226-052655 | FAIL line 133, until: scene is 0.0, wanted = 1.0 | - |
| 61:0 | sh_rope_crossing | sh_scavenger_hub_2 | 5 | 143 | not sent | 20261226-050120 | pass | ok |
| 61:1 | sh_rope_crossing_arrow_attack | sh_scavenger_hub_2 | 7 | 331 | not sent | 20261226-050120 | FAIL line 69, until: Lara died | - |
| 61:2 | sh_rope_crossing_midpoint | sh_scavenger_hub_2 | 2 | 301 | not sent | 20261226-050819 | FAIL line 17, until: scene is 0.0, wanted = 1.0 | - |
| 61:3 | scav_hub_2_dynamite_fight_intro | sh_scavenger_hub_2 | 1 | 356 | not sent | 20261226-051227 | FAIL line 19, until: the scene stands among the wrong level pieces | ok |
| 61:4 | sh_dynfight_archer | sh_scavenger_hub_2 | 7 | 122 | not sent | 20261226-051557 | pass | ok |
| 61:5 | sh_post_dynfight | sh_scavenger_hub_2 | 2 | 792 | not sent | 20261226-051557 | pass | ok |
| 61:6 | guardianangelpart1 | sh_scavenger_hub_2 | 12 | 1944 | not sent | 20261226-051557 | pass | ok |
| 61:7 | grimdeathscene | sh_scavenger_hub_2 | 10 | 1351 | not sent | 20261226-051557 | pass | ok |
| 62:0 | sb_15_get_ascender | sb_15 | 3 | 371 | not sent | 20261226-044457 | pass | ok |
| 62:1 | escapetheendurance | sb_15 | 1 | 357 | not sent | 20261226-044457 | pass | ok |
| 63:0 | ge_03_tankintro | ge_03 | 5 | 191 | not sent | 20261226-033458 | FAIL line 19, until: the scene stands among the wrong level pieces | ok |
| 64:0 | ge_04_turretintro | ge_04 | 3 | 508 | not sent | 20261226-033831 | pass | ok |
| 64:1 | ge_04_holdtheline | ge_04 | 6 | 592 | not sent | 20261226-033831 | pass | ok |
| 64:2 | ge_04_holdtheline_success | ge_04 | 3 | 638 | not sent | 20261226-033831 | pass | ok |
| 65:0 | ge_07_spotlightintro | ge_07 | 5 | 251 | not sent | 20261226-033831 | pass | ok |
| 65:1 | gettothechopper | ge_07 | 2 | 564 | not sent | 20261226-033831 | pass | ok |
| 66:0 | ge_08_molotovthrow | ge_08 | 2 | 161 | not sent | 20261226-033831 | pass | ok |
| 67:0 | ma_run_out | ma_puzzle | 9 | 566 | not sent | 20261226-033831 | pass | unsure: #28 #29 |
| 67:1 | himikostomb | ma_puzzle | 6 | 3356 | not sent | 20261226-033831 | pass | unsure: #30 |
| 67:2 | himikostomb2 | ma_puzzle | 6 | 1720 | not sent | 20261226-033831 | FAIL line 195, until: the scene stands among the wrong level pieces | ok |
| 68:0 | ma_monastery_runout_stalker_fail | ma_run_out | 3 | 131 | not sent | 20261226-035027 | FAIL line 17, until: scene is 0.0, wanted = 1.0 | - |
| 69:0 | matthiusroom | ge_02 | 6 | 794 | not sent | 20261226-033016 | pass | unsure: #26 |
| 70:0 | newdiscovery | si_25_tomb | 5 | 3671 | not sent | 20261226-052655 | pass | ok |
| 71:0 | oni_butchering_scavs | si_research | 8 | 121 | not sent | 20261226-052655 | pass | odd: #33 |
| 72:0 | resuscitation | rc_01_marsh | 10 | 3819 | not sent | 20261226-042252 | pass | ok |
| 72:1 | payingrespects_a | rc_01_marsh | 6 | 1404 | not sent | 20261226-042252 | FAIL line 87, until: scene is 1.0, wanted = 0.0 | ok |
| 72:2 | payingrespects_b | rc_01_marsh | 14 | 5347 | not sent | 20261226-043319 | pass | ok |
| 73:0 | plane_crash_intro_storm | slide_of_insanity | 3 | 941 | not sent | 20261226-052655 | pass | unsure: #42 |
| 74:0 | sh_fire_gate | sh_scavenger_hub | 6 | 410 | not sent | 20261226-045249 | FAIL line 17, until: scene is 0.0, wanted = 1.0 | - |
| 74:1 | sh_firegate_part2 | sh_scavenger_hub | 5 | 326 | not sent | 20261226-045656 | pass | ok |
| 74:2 | sh_fire_gate_death | sh_scavenger_hub | 4 | 146 | not sent | 20261226-045656 | FAIL line 33, until: scene is 0.0, wanted = 1.0 | - |
| 74:3 | sh_post_heal | sh_scavenger_hub | 6 | 1851 | not sent | 20261226-050120 | pass | ok |
| 74:4 | rambowmoment | sh_scavenger_hub | 11 | 3177 | not sent | 20261226-050120 | pass | ok |
| 75:0 | rc_15_camp_hunter_intro | rc_15_camp | 3 | 870 | not sent | 20261226-043319 | FAIL line 37, until: scene is 0.0, wanted = 1.0 | - |
| 75:1 | rc_15_camp_hunter_success | rc_15_camp | 2 | 530 | not sent | 20261226-044054 | FAIL line 17, until: scene is 0.0, wanted = 1.0 | - |
| 76:0 | returnendurance_memories | sb_16 | 3 | 771 | not sent | 20261226-044457 | pass | ok |
| 77:0 | tt_lastmin | tt_two_towers | 4 | 726 | not sent | 20261226-055544 | pass | ok |
| 77:1 | tt_onlywayisup | tt_two_towers | 2 | 351 | not sent | 20261226-055544 | pass | ok |
| 77:2 | shelling | tt_two_towers | 6 | 521 | not sent | 20261226-055544 | pass | ok |
| 78:0 | tb_skyboat_preload | tb_to_beach | 2 | 157 | not sent | 20261226-053713 | pass | ok |
| 78:1 | tb_skyboat_one | tb_to_beach | 13 | 585 | not sent | 20261226-053713 | pass | ok |
| 78:2 | tb_skyboat_two | tb_to_beach | 15 | 827 | not sent | 20261226-053713 | pass | ok |
| 79:0 | thechosenone | ge_02_a | 13 | 5612 | not sent | 20261226-033016 | FAIL line 38, until: the scene stands among the wrong level pieces | - |
| 80:0 | thehelicopter | tt_connector_to_rc_01_marsh | 12 | 2041 | not sent | 20261226-055051 | pass | ok |
| 80:1 | thehelicopter_stationary | tt_connector_to_rc_01_marsh | 12 | 2077 | not sent | 20261226-055051 | FAIL line 32, friend-scene: the level pieces of the scene are not known | - |
| 81:0 | thetruth | qt_hall_of_queens | 3 | 1581 | not sent | 20261226-041245 | pass | unsure: #40 |
| 82:0 | vh_rc_snareintro | vh_cliffs_to_hub_connector_b | 4 | 177 | not sent | 20261226-055544 | pass | ok |
| 82:1 | vh_rc_snareoutro | vh_cliffs_to_hub_connector_b | 3 | 351 | not sent | 20261226-055544 | pass | unsure: #44 |
| 83:0 | ww2sos_02_snare_trap | ww2_sos_02 | 3 | 701 | not sent | 20261226-061604 | pass | ok |
| 84:0 | ww2sos_flint_powerup | ww2sos_05 | 3 | 350 | not sent | 20261226-061604 | pass | ok |
| 85:0 | ww2sos_scav_window_break | ww2sos_gas_puzzle | 3 | 204 | not sent | 20261226-061604 | pass | ok |
| 130:0 | tr_vs_outro | tr_01_scavhub | 1 | 181 | not sent | 20261226-053713 | FAIL line 69, until: scene is 0.0, wanted = 1.0 | - |
| 130:1 | tr_vs_intro_scavenger | tr_01_scavhub | 1 | 336 | not sent | 20261226-054245 | FAIL line 17, until: scene is 0.0, wanted = 1.0 | - |
| 130:2 | tr_vs_intro_survivor | tr_01_scavhub | 4 | 336 | not sent | 20261226-054648 | FAIL line 17, until: scene is 0.0, wanted = 1.0 | - |

## Cases

One run each on 2026-12-26, build 20261226-0155. Case scripts not in `tests/ingame/scripts/` stayed on one machine (`local-tmp/campaign/cases/`). Every run ended `RESULT PASS`.

| Case | Passes when | Script | Run | Result |
|---|---|---|---|---|
| Friends at 165 and 175 units | starts at the first, waits at the second | distance (local) | 20261226-075851 | pass |
| Scene that cannot be played | own controls back within 15 s | scene-unknown | 20261226-071542 | pass |
| Both ask at once, same and different scene | exactly one plays, then own controls | both-ask | 20261226-080221 | pass |
| Second scene within 2 s of the first | both play, own pieces back | scene-chain | 20261226-080709 | pass |
| Most actors, three friends | no actor missing, three models back within 8 s | many-actors, four-players | 20261226-081505, 081112 | partly: the most actors ran with one friend; three friends ran another scene |
| Friend late by 0.4, 2.9, 4 s, then silent | watches to the end; when silent, controls back within 7 s | late (local) | 20261226-081932 | pass |
| Actors of several level states | no actor missing, bones right | the table above | several | fails: 32:0 stands among wrong level pieces, 47:1 is given up, Lara died at 27:1; 6:0, 17:0, 17:1, 27:0, 27:2, 27:4, 33:10, 38:1, 47:0 pass |
| Walkable event | the friend walks, own controls stay | walkable-event, walkable-event-acting | 20261226-075059, 075425 | pass with 49:4; 71:0 played with a black picture, 61:2 is given up, none was started by a level's own script |
| Friend leaves, dies, reloads: held, gathering, running | no wait longer than 5 s for someone who cannot come | friend-asks, leaves-held (local), ask-interrupted, scene-death | 20261226-071858, 082446, 082811, 083236 | pass |
| Button prompt | acting player's press counts, watcher's does not | - | - | unproven: no picture showed a scene with a button prompt |
| Scene that changes the level | own controls in the new level, no borrowed piece left | scene-chain, scene-leaves | 20261226-080709, 083607 | unproven: a level change during a scene passes but own controls and pieces are not checked after it; a scene that ends in the main menu only has its run pass |
| Costume, hair, weapon around a scene | the same before and after | costumes, gear | 20261226-074711, 074041 | partly: the costume is checked around a scene, hair and weapons are not |

The other scripts run once: camera-event (20261226-071210), scene-looks (072434), climb (072817), bow (073127), bow-friend (073439), gear-bow (073739), weapons (074402), other-level (083957), solid-friend (084345), own-places (084737), scene-asked (085047): all pass.

The real chain of 49:2 (struggle, shot, wound read and sent) was not reached: after 49:1 was asked for, the level started nothing by itself in 45 s (run 20261226-085413).

Pictures of friends in these runs: entries 49 to 54. Hair, holstered and drawn pistol and bow were there. No script had a lit torch or another weapon in a friend's hand. Neither panel line `Friends are too far from each other` nor `Go back to where the scene waits` was seen; four-players showed a line ending in `is too far: 30.0 m`.
