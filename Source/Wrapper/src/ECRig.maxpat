{
  "patcher": {
    "fileversion": 1,
    "appversion": {
      "major": 9,
      "minor": 0,
      "revision": 8,
      "architecture": "x64",
      "modernui": 1
    },
    "classnamespace": "box",
    "rect": [
      100,
      100,
      840,
      650
    ],
    "openrect": [
      0,
      0,
      380,
      169
    ],
    "openinpresentation": 1,
    "devicewidth": 380.0,
    "bgcolor": [
      0.22,
      0.227,
      0.224,
      1
    ],
    "default_fontname": "Arial",
    "default_fontsize": 11.0,
    "boxes": [
      {
        "box": {
          "maxclass": "live.dial",
          "numinlets": 1,
          "numoutlets": 2,
          "outlettype": [
            "",
            "float"
          ],
          "parameter_enable": 1,
          "showname": 0,
          "shownumber": 0,
          "appearance": 1,
          "activedialcolor": [
            0.72,
            0.91,
            0.69,
            1
          ],
          "activefgdialcolor": [
            0.28,
            0.34,
            0.3,
            1
          ],
          "activeneedlecolor": [
            0.96,
            0.94,
            0.82,
            1
          ],
          "saved_attribute_attributes": {
            "valueof": {
              "parameter_longname": "ECRig Whisper",
              "parameter_shortname": "Whisper",
              "parameter_initial_enable": 0,
              "parameter_initial": [
                0
              ],
              "parameter_mmin": 0,
              "parameter_mmax": 10,
              "parameter_type": 0,
              "parameter_invisible": 0,
              "parameter_order": 3,
              "parameter_unitstyle": 1,
              "parameter_modmode": 3
            },
            "activedialcolor": {
              "expression": ""
            },
            "activefgdialcolor": {
              "expression": ""
            },
            "activeneedlecolor": {
              "expression": ""
            }
          },
          "id": "rig_whisper",
          "varname": "rig_whisper",
          "patching_rect": [
            193,
            5,
            24,
            24
          ],
          "presentation": 1,
          "presentation_rect": [
            193,
            5,
            24,
            24
          ],
          "annotation": "ECAmp Whisper \u00b7 0\u201310"
        }
      },
      {
        "box": {
          "maxclass": "live.dial",
          "numinlets": 1,
          "numoutlets": 2,
          "outlettype": [
            "",
            "float"
          ],
          "parameter_enable": 1,
          "showname": 0,
          "shownumber": 0,
          "appearance": 1,
          "activedialcolor": [
            0.72,
            0.91,
            0.69,
            1
          ],
          "activefgdialcolor": [
            0.28,
            0.34,
            0.3,
            1
          ],
          "activeneedlecolor": [
            0.96,
            0.94,
            0.82,
            1
          ],
          "saved_attribute_attributes": {
            "valueof": {
              "parameter_longname": "ECRig Noise",
              "parameter_shortname": "Noise",
              "parameter_initial_enable": 0,
              "parameter_initial": [
                0
              ],
              "parameter_mmin": 0,
              "parameter_mmax": 10,
              "parameter_type": 0,
              "parameter_invisible": 0,
              "parameter_order": 2,
              "parameter_unitstyle": 1,
              "parameter_modmode": 3
            },
            "activedialcolor": {
              "expression": ""
            },
            "activefgdialcolor": {
              "expression": ""
            },
            "activeneedlecolor": {
              "expression": ""
            }
          },
          "id": "rig_noise",
          "varname": "rig_noise",
          "patching_rect": [
            115,
            5,
            24,
            24
          ],
          "presentation": 1,
          "presentation_rect": [
            115,
            5,
            24,
            24
          ],
          "annotation": "ECAmp Noise \u00b7 0\u201310"
        }
      },
      {
        "box": {
          "id": "rig_swell",
          "maxclass": "live.text",
          "numinlets": 1,
          "numoutlets": 2,
          "patching_rect": [
            225,
            6,
            56,
            21
          ],
          "varname": "rig_swell",
          "presentation": 1,
          "presentation_rect": [
            225,
            6,
            56,
            21
          ],
          "text": "Swell",
          "texton": "Swell",
          "mode": 1,
          "fontsize": 11.0,
          "activebgcolor": [
            0.125,
            0.169,
            0.137,
            1
          ],
          "bordercolor": [
            0.55,
            0.6,
            0.57,
            1
          ],
          "activebgoncolor": [
            0.63,
            0.84,
            0.62,
            1
          ],
          "activetextcolor": [
            0.92,
            0.93,
            0.89,
            1
          ],
          "activetextoncolor": [
            0.06,
            0.09,
            0.07,
            1
          ],
          "parameter_enable": 1,
          "saved_attribute_attributes": {
            "valueof": {
              "parameter_longname": "ECRig Swell",
              "parameter_shortname": "Swell",
              "parameter_initial_enable": 0,
              "parameter_initial": [
                0
              ],
              "parameter_mmin": 0,
              "parameter_mmax": 1,
              "parameter_type": 2,
              "parameter_invisible": 0,
              "parameter_order": 1,
              "parameter_enum": [
                "Off",
                "On"
              ]
            },
            "activebgcolor": {
              "expression": ""
            },
            "bordercolor": {
              "expression": ""
            },
            "activebgoncolor": {
              "expression": ""
            },
            "activetextcolor": {
              "expression": ""
            },
            "activetextoncolor": {
              "expression": ""
            }
          },
          "annotation": "ECAmp Swell \u00b7 Off / On"
        }
      },
      {
        "box": {
          "id": "rig_offset",
          "maxclass": "live.menu",
          "numinlets": 1,
          "numoutlets": 3,
          "patching_rect": [
            62,
            140,
            198,
            21
          ],
          "varname": "rig_offset",
          "presentation": 1,
          "presentation_rect": [
            62,
            140,
            198,
            21
          ],
          "items": [
            "Standard",
            ",",
            "Sweetened GTR",
            ",",
            "Electric Sweet",
            ",",
            "G Compensation",
            ",",
            "James Taylor"
          ],
          "fontsize": 11.0,
          "activebgcolor": [
            0.063,
            0.082,
            0.075,
            1
          ],
          "bordercolor": [
            0.38,
            0.43,
            0.38,
            1
          ],
          "textcolor": [
            0.92,
            0.93,
            0.89,
            1
          ],
          "parameter_enable": 1,
          "saved_attribute_attributes": {
            "valueof": {
              "parameter_longname": "ECRig Offset",
              "parameter_shortname": "Offset",
              "parameter_type": 2,
              "parameter_enum": [
                "Standard",
                "Sweetened GTR",
                "Electric Sweet",
                "G Compensation",
                "James Taylor"
              ],
              "parameter_mmin": 0,
              "parameter_mmax": 4,
              "parameter_initial": [
                0
              ],
              "parameter_initial_enable": 0
            },
            "activebgcolor": {
              "expression": ""
            },
            "bordercolor": {
              "expression": ""
            },
            "textcolor": {
              "expression": ""
            }
          }
        }
      },
      {
        "box": {
          "id": "rig_mute",
          "maxclass": "live.text",
          "numinlets": 1,
          "numoutlets": 2,
          "patching_rect": [
            274,
            140,
            94,
            21
          ],
          "varname": "rig_mute",
          "presentation": 1,
          "presentation_rect": [
            274,
            140,
            94,
            21
          ],
          "text": "Tune / Mute",
          "texton": "MUTED",
          "mode": 1,
          "fontsize": 11.0,
          "activebgcolor": [
            0.125,
            0.169,
            0.137,
            1
          ],
          "bordercolor": [
            0.55,
            0.6,
            0.57,
            1
          ],
          "activebgoncolor": [
            0.61,
            0.4,
            0.12,
            1
          ],
          "activetextcolor": [
            0.92,
            0.93,
            0.89,
            1
          ],
          "activetextoncolor": [
            1,
            0.95,
            0.8,
            1
          ],
          "parameter_enable": 1,
          "saved_attribute_attributes": {
            "valueof": {
              "parameter_longname": "ECRig Tuner mute",
              "parameter_shortname": "Tune / Mute",
              "parameter_type": 2,
              "parameter_enum": [
                "Off",
                "On"
              ],
              "parameter_mmin": 0,
              "parameter_mmax": 1,
              "parameter_initial": [
                0
              ],
              "parameter_initial_enable": 0
            },
            "activebgcolor": {
              "expression": ""
            },
            "bordercolor": {
              "expression": ""
            },
            "activebgoncolor": {
              "expression": ""
            },
            "activetextcolor": {
              "expression": ""
            },
            "activetextoncolor": {
              "expression": ""
            }
          }
        }
      },
      {
        "box": {
          "id": "rig_amp",
          "maxclass": "textbutton",
          "numinlets": 1,
          "numoutlets": 3,
          "patching_rect": [
            290,
            6,
            78,
            21
          ],
          "varname": "rig_amp",
          "presentation": 1,
          "presentation_rect": [
            290,
            6,
            78,
            21
          ],
          "text": "Open Amp",
          "texton": "Open Amp",
          "mode": 0,
          "fontsize": 11.0,
          "bgcolor": [
            0.125,
            0.169,
            0.137,
            1
          ],
          "bordercolor": [
            0.55,
            0.6,
            0.57,
            1
          ],
          "textcolor": [
            0.92,
            0.93,
            0.89,
            1
          ],
          "textoncolor": [
            0.92,
            0.93,
            0.89,
            1
          ],
          "textovercolor": [
            1,
            1,
            0.95,
            1
          ],
          "parameter_enable": 0,
          "saved_attribute_attributes": {
            "bgcolor": {
              "expression": ""
            },
            "bordercolor": {
              "expression": ""
            },
            "textcolor": {
              "expression": ""
            },
            "textoncolor": {
              "expression": ""
            },
            "textovercolor": {
              "expression": ""
            }
          }
        }
      },
      {
        "box": {
          "id": "rig_in",
          "maxclass": "newobj",
          "numinlets": 0,
          "numoutlets": 2,
          "patching_rect": [
            20,
            220,
            210,
            22
          ],
          "varname": "rig_in",
          "text": "plugin~",
          "outlettype": [
            "signal",
            "signal"
          ]
        }
      },
      {
        "box": {
          "id": "rig_au",
          "maxclass": "newobj",
          "numinlets": 2,
          "numoutlets": 8,
          "patching_rect": [
            20,
            280,
            210,
            22
          ],
          "varname": "rig_au",
          "text": "vst~ 2 2 \"C74_AU:/ECAmp\" @parameter_enable 1 @autosave 1",
          "outlettype": [
            "signal",
            "signal",
            "",
            "list",
            "int",
            "",
            "",
            ""
          ],
          "autosave": 1,
          "viewvisibility": 0,
          "saved_object_attributes": {
            "parameter_enable": 1,
            "parameter_mappable": 0
          },
          "saved_attribute_attributes": {
            "valueof": {
              "parameter_longname": "ECRig AU State",
              "parameter_shortname": "AU State",
              "parameter_type": 3,
              "parameter_invisible": 1,
              "parameter_modmode": 0
            }
          }
        }
      },
      {
        "box": {
          "id": "rig_out",
          "maxclass": "newobj",
          "numinlets": 2,
          "numoutlets": 0,
          "patching_rect": [
            20,
            410,
            210,
            22
          ],
          "varname": "rig_out",
          "text": "plugout~"
        }
      },
      {
        "box": {
          "id": "rig_sum",
          "maxclass": "newobj",
          "numinlets": 2,
          "numoutlets": 1,
          "patching_rect": [
            360,
            220,
            210,
            22
          ],
          "varname": "rig_sum",
          "text": "+~",
          "outlettype": [
            "signal"
          ]
        }
      },
      {
        "box": {
          "id": "rig_mono",
          "maxclass": "newobj",
          "numinlets": 2,
          "numoutlets": 1,
          "patching_rect": [
            360,
            250,
            210,
            22
          ],
          "varname": "rig_mono",
          "text": "*~ 0.5",
          "outlettype": [
            "signal"
          ]
        }
      },
      {
        "box": {
          "id": "rig_lowpass",
          "maxclass": "newobj",
          "numinlets": 2,
          "numoutlets": 1,
          "patching_rect": [
            360,
            275,
            210,
            22
          ],
          "varname": "rig_lowpass",
          "text": "onepole~ 3000",
          "outlettype": [
            "signal"
          ]
        }
      },
      {
        "box": {
          "id": "rig_buffer",
          "maxclass": "newobj",
          "numinlets": 1,
          "numoutlets": 1,
          "patching_rect": [
            620,
            220,
            210,
            22
          ],
          "varname": "rig_buffer",
          "text": "buffer~ #0_rig_pitch 1000 1"
        }
      },
      {
        "box": {
          "id": "rig_record",
          "maxclass": "newobj",
          "numinlets": 2,
          "numoutlets": 1,
          "patching_rect": [
            360,
            305,
            210,
            22
          ],
          "varname": "rig_record",
          "text": "record~ #0_rig_pitch 1 @loop 1",
          "outlettype": [
            "signal"
          ]
        }
      },
      {
        "box": {
          "id": "rig_phase",
          "maxclass": "newobj",
          "numinlets": 2,
          "numoutlets": 1,
          "patching_rect": [
            360,
            340,
            210,
            22
          ],
          "varname": "rig_phase",
          "text": "snapshot~ 50"
        }
      },
      {
        "box": {
          "id": "rig_pitch_msg",
          "maxclass": "newobj",
          "numinlets": 1,
          "numoutlets": 1,
          "patching_rect": [
            620,
            280,
            210,
            22
          ],
          "varname": "rig_pitch_msg",
          "text": "prepend analyse"
        }
      },
      {
        "box": {
          "id": "rig_names_msg",
          "maxclass": "newobj",
          "numinlets": 1,
          "numoutlets": 1,
          "patching_rect": [
            20,
            320,
            210,
            22
          ],
          "varname": "rig_names_msg",
          "text": "prepend paramname"
        }
      },
      {
        "box": {
          "id": "rig_values_msg",
          "maxclass": "newobj",
          "numinlets": 1,
          "numoutlets": 1,
          "patching_rect": [
            20,
            350,
            210,
            22
          ],
          "varname": "rig_values_msg",
          "text": "prepend paramvalue"
        }
      },
      {
        "box": {
          "id": "rig_bridge",
          "maxclass": "newobj",
          "numinlets": 1,
          "numoutlets": 2,
          "patching_rect": [
            360,
            480,
            210,
            22
          ],
          "varname": "rig_bridge",
          "text": "v8 ecrig_bridge.js #0_rig_pitch"
        }
      },
      {
        "box": {
          "id": "rig_offset_msg",
          "maxclass": "newobj",
          "numinlets": 1,
          "numoutlets": 1,
          "patching_rect": [
            20,
            480,
            210,
            22
          ],
          "varname": "rig_offset_msg",
          "text": "prepend offset"
        }
      },
      {
        "box": {
          "id": "rig_mute_msg",
          "maxclass": "newobj",
          "numinlets": 1,
          "numoutlets": 1,
          "patching_rect": [
            20,
            510,
            210,
            22
          ],
          "varname": "rig_mute_msg",
          "text": "prepend muting"
        }
      },
      {
        "box": {
          "id": "rig_amp_msg",
          "maxclass": "message",
          "numinlets": 2,
          "numoutlets": 1,
          "patching_rect": [
            20,
            540,
            80,
            22
          ],
          "varname": "rig_amp_msg",
          "text": "amp"
        }
      },
      {
        "box": {
          "id": "rig_timer",
          "maxclass": "newobj",
          "numinlets": 2,
          "numoutlets": 1,
          "patching_rect": [
            360,
            385,
            210,
            22
          ],
          "varname": "rig_timer",
          "text": "qmetro 50"
        }
      },
      {
        "box": {
          "id": "rig_tick",
          "maxclass": "message",
          "numinlets": 2,
          "numoutlets": 1,
          "patching_rect": [
            360,
            420,
            80,
            22
          ],
          "varname": "rig_tick",
          "text": "tick"
        }
      },
      {
        "box": {
          "id": "rig_load",
          "maxclass": "newobj",
          "numinlets": 1,
          "numoutlets": 1,
          "patching_rect": [
            620,
            320,
            210,
            22
          ],
          "varname": "rig_load",
          "text": "loadbang"
        }
      },
      {
        "box": {
          "id": "rig_dsp",
          "maxclass": "newobj",
          "numinlets": 1,
          "numoutlets": 4,
          "patching_rect": [
            620,
            450,
            210,
            22
          ],
          "varname": "rig_dsp",
          "text": "dspstate~"
        }
      },
      {
        "box": {
          "id": "rig_dsp_start",
          "maxclass": "newobj",
          "numinlets": 1,
          "numoutlets": 2,
          "patching_rect": [
            620,
            480,
            210,
            22
          ],
          "varname": "rig_dsp_start",
          "text": "sel 1"
        }
      },
      {
        "box": {
          "id": "rig_dsp_msg",
          "maxclass": "newobj",
          "numinlets": 1,
          "numoutlets": 1,
          "patching_rect": [
            620,
            510,
            210,
            22
          ],
          "varname": "rig_dsp_msg",
          "text": "prepend audio_state"
        }
      },
      {
        "box": {
          "id": "rig_enable",
          "maxclass": "message",
          "numinlets": 2,
          "numoutlets": 1,
          "patching_rect": [
            620,
            350,
            80,
            22
          ],
          "varname": "rig_enable",
          "text": "1"
        }
      },
      {
        "box": {
          "id": "rig_latency_route",
          "maxclass": "newobj",
          "numinlets": 1,
          "numoutlets": 2,
          "patching_rect": [
            360,
            520,
            210,
            22
          ],
          "varname": "rig_latency_route",
          "text": "route latency"
        }
      },
      {
        "box": {
          "id": "rig_latency_change",
          "maxclass": "newobj",
          "numinlets": 1,
          "numoutlets": 1,
          "patching_rect": [
            360,
            550,
            210,
            22
          ],
          "varname": "rig_latency_change",
          "text": "change -1"
        }
      },
      {
        "box": {
          "id": "rig_latency_msg",
          "maxclass": "newobj",
          "numinlets": 1,
          "numoutlets": 1,
          "patching_rect": [
            360,
            580,
            210,
            22
          ],
          "varname": "rig_latency_msg",
          "text": "prepend latency"
        }
      },
      {
        "box": {
          "id": "rig_thisdevice",
          "maxclass": "newobj",
          "numinlets": 1,
          "numoutlets": 3,
          "patching_rect": [
            620,
            385,
            210,
            22
          ],
          "varname": "rig_thisdevice",
          "text": "live.thisdevice"
        }
      },
      {
        "box": {
          "id": "rig_live_ready",
          "maxclass": "message",
          "numinlets": 2,
          "numoutlets": 1,
          "patching_rect": [
            620,
            420,
            100,
            22
          ],
          "varname": "rig_live_ready",
          "text": "live_ready"
        }
      },
      {
        "box": {
          "id": "rig_display",
          "maxclass": "jsui",
          "numinlets": 1,
          "numoutlets": 0,
          "patching_rect": [
            0,
            0,
            380,
            169
          ],
          "varname": "rig_display",
          "presentation": 1,
          "presentation_rect": [
            0,
            0,
            380,
            169
          ],
          "filename": "ecrig_tuner_ui.js",
          "jsarguments": [],
          "parameter_enable": 0,
          "border": 0
        }
      },
      {
        "box": {
          "id": "rig_swell_msg",
          "varname": "rig_swell_msg",
          "maxclass": "newobj",
          "text": "prepend swell",
          "numinlets": 1,
          "numoutlets": 1,
          "patching_rect": [
            20,
            598,
            145,
            22
          ]
        }
      },
      {
        "box": {
          "id": "rig_noise_msg",
          "varname": "rig_noise_msg",
          "maxclass": "newobj",
          "text": "prepend noise",
          "numinlets": 1,
          "numoutlets": 1,
          "patching_rect": [
            178,
            598,
            145,
            22
          ]
        }
      },
      {
        "box": {
          "id": "rig_whisper_msg",
          "varname": "rig_whisper_msg",
          "maxclass": "newobj",
          "text": "prepend whisper",
          "numinlets": 1,
          "numoutlets": 1,
          "patching_rect": [
            336,
            598,
            145,
            22
          ]
        }
      }
    ],
    "lines": [
      {
        "patchline": {
          "source": [
            "rig_in",
            0
          ],
          "destination": [
            "rig_au",
            0
          ]
        }
      },
      {
        "patchline": {
          "source": [
            "rig_au",
            0
          ],
          "destination": [
            "rig_out",
            0
          ]
        }
      },
      {
        "patchline": {
          "source": [
            "rig_in",
            0
          ],
          "destination": [
            "rig_sum",
            0
          ]
        }
      },
      {
        "patchline": {
          "source": [
            "rig_in",
            1
          ],
          "destination": [
            "rig_au",
            1
          ]
        }
      },
      {
        "patchline": {
          "source": [
            "rig_au",
            1
          ],
          "destination": [
            "rig_out",
            1
          ]
        }
      },
      {
        "patchline": {
          "source": [
            "rig_in",
            1
          ],
          "destination": [
            "rig_sum",
            1
          ]
        }
      },
      {
        "patchline": {
          "source": [
            "rig_sum",
            0
          ],
          "destination": [
            "rig_mono",
            0
          ]
        }
      },
      {
        "patchline": {
          "source": [
            "rig_mono",
            0
          ],
          "destination": [
            "rig_lowpass",
            0
          ]
        }
      },
      {
        "patchline": {
          "source": [
            "rig_lowpass",
            0
          ],
          "destination": [
            "rig_record",
            0
          ]
        }
      },
      {
        "patchline": {
          "source": [
            "rig_record",
            0
          ],
          "destination": [
            "rig_phase",
            0
          ]
        }
      },
      {
        "patchline": {
          "source": [
            "rig_phase",
            0
          ],
          "destination": [
            "rig_pitch_msg",
            0
          ]
        }
      },
      {
        "patchline": {
          "source": [
            "rig_pitch_msg",
            0
          ],
          "destination": [
            "rig_bridge",
            0
          ]
        }
      },
      {
        "patchline": {
          "source": [
            "rig_names_msg",
            0
          ],
          "destination": [
            "rig_bridge",
            0
          ]
        }
      },
      {
        "patchline": {
          "source": [
            "rig_values_msg",
            0
          ],
          "destination": [
            "rig_bridge",
            0
          ]
        }
      },
      {
        "patchline": {
          "source": [
            "rig_bridge",
            0
          ],
          "destination": [
            "rig_au",
            0
          ]
        }
      },
      {
        "patchline": {
          "source": [
            "rig_offset",
            0
          ],
          "destination": [
            "rig_offset_msg",
            0
          ]
        }
      },
      {
        "patchline": {
          "source": [
            "rig_offset_msg",
            0
          ],
          "destination": [
            "rig_bridge",
            0
          ]
        }
      },
      {
        "patchline": {
          "source": [
            "rig_mute",
            0
          ],
          "destination": [
            "rig_mute_msg",
            0
          ]
        }
      },
      {
        "patchline": {
          "source": [
            "rig_mute_msg",
            0
          ],
          "destination": [
            "rig_bridge",
            0
          ]
        }
      },
      {
        "patchline": {
          "source": [
            "rig_amp",
            0
          ],
          "destination": [
            "rig_amp_msg",
            0
          ]
        }
      },
      {
        "patchline": {
          "source": [
            "rig_amp_msg",
            0
          ],
          "destination": [
            "rig_bridge",
            0
          ]
        }
      },
      {
        "patchline": {
          "source": [
            "rig_thisdevice",
            0
          ],
          "destination": [
            "rig_live_ready",
            0
          ]
        }
      },
      {
        "patchline": {
          "source": [
            "rig_live_ready",
            0
          ],
          "destination": [
            "rig_bridge",
            0
          ]
        }
      },
      {
        "patchline": {
          "source": [
            "rig_load",
            0
          ],
          "destination": [
            "rig_enable",
            0
          ]
        }
      },
      {
        "patchline": {
          "source": [
            "rig_enable",
            0
          ],
          "destination": [
            "rig_timer",
            0
          ]
        }
      },
      {
        "patchline": {
          "source": [
            "rig_enable",
            0
          ],
          "destination": [
            "rig_record",
            0
          ]
        }
      },
      {
        "patchline": {
          "source": [
            "rig_timer",
            0
          ],
          "destination": [
            "rig_tick",
            0
          ]
        }
      },
      {
        "patchline": {
          "source": [
            "rig_tick",
            0
          ],
          "destination": [
            "rig_bridge",
            0
          ]
        }
      },
      {
        "patchline": {
          "source": [
            "rig_latency_route",
            0
          ],
          "destination": [
            "rig_latency_change",
            0
          ]
        }
      },
      {
        "patchline": {
          "source": [
            "rig_latency_change",
            0
          ],
          "destination": [
            "rig_latency_msg",
            0
          ]
        }
      },
      {
        "patchline": {
          "source": [
            "rig_latency_msg",
            0
          ],
          "destination": [
            "rig_thisdevice",
            0
          ]
        }
      },
      {
        "patchline": {
          "source": [
            "rig_au",
            2
          ],
          "destination": [
            "rig_names_msg",
            0
          ]
        }
      },
      {
        "patchline": {
          "source": [
            "rig_au",
            3
          ],
          "destination": [
            "rig_values_msg",
            0
          ]
        }
      },
      {
        "patchline": {
          "source": [
            "rig_bridge",
            1
          ],
          "destination": [
            "rig_latency_route",
            0
          ]
        }
      },
      {
        "patchline": {
          "source": [
            "rig_mono",
            0
          ],
          "destination": [
            "rig_dsp",
            0
          ]
        }
      },
      {
        "patchline": {
          "source": [
            "rig_dsp",
            0
          ],
          "destination": [
            "rig_dsp_start",
            0
          ]
        }
      },
      {
        "patchline": {
          "source": [
            "rig_dsp_start",
            0
          ],
          "destination": [
            "rig_enable",
            0
          ]
        }
      },
      {
        "patchline": {
          "source": [
            "rig_dsp",
            0
          ],
          "destination": [
            "rig_dsp_msg",
            0
          ]
        }
      },
      {
        "patchline": {
          "source": [
            "rig_dsp_msg",
            0
          ],
          "destination": [
            "rig_bridge",
            0
          ]
        }
      },
      {
        "patchline": {
          "source": [
            "rig_swell",
            0
          ],
          "destination": [
            "rig_swell_msg",
            0
          ]
        }
      },
      {
        "patchline": {
          "source": [
            "rig_swell_msg",
            0
          ],
          "destination": [
            "rig_bridge",
            0
          ]
        }
      },
      {
        "patchline": {
          "source": [
            "rig_noise",
            0
          ],
          "destination": [
            "rig_noise_msg",
            0
          ]
        }
      },
      {
        "patchline": {
          "source": [
            "rig_noise_msg",
            0
          ],
          "destination": [
            "rig_bridge",
            0
          ]
        }
      },
      {
        "patchline": {
          "source": [
            "rig_whisper",
            0
          ],
          "destination": [
            "rig_whisper_msg",
            0
          ]
        }
      },
      {
        "patchline": {
          "source": [
            "rig_whisper_msg",
            0
          ],
          "destination": [
            "rig_bridge",
            0
          ]
        }
      }
    ],
    "parameters": {
      "inherited_shortname": 1,
      "rig_offset": [
        "ECRig Offset",
        "Offset",
        0
      ],
      "rig_mute": [
        "ECRig Tuner mute",
        "Tune / Mute",
        0
      ],
      "rig_au": [
        "ECRig AU State",
        "AU State",
        0
      ],
      "rig_swell": [
        "ECRig Swell",
        "Swell",
        0
      ],
      "rig_noise": [
        "ECRig Noise",
        "Noise",
        0
      ],
      "rig_whisper": [
        "ECRig Whisper",
        "Whisper",
        0
      ],
      "parameterbanks": {
        "0": {
          "index": 0,
          "name": "ECRig",
          "parameters": [
            "ECRig Swell",
            "ECRig Noise",
            "ECRig Whisper",
            "-",
            "ECRig Offset",
            "ECRig Tuner mute",
            "-",
            "-"
          ]
        }
      }
    },
    "project": {
      "version": 1,
      "creationdate": 3879069464,
      "modificationdate": 3879069464,
      "viewrect": [
        0,
        0,
        300,
        500
      ],
      "autoorganize": 1,
      "hideprojectwindow": 1,
      "showdependencies": 1,
      "autolocalize": 0,
      "contents": {
        "patchers": {}
      },
      "layout": {},
      "searchpath": {},
      "detailsvisible": 0,
      "amxdtype": 1633771873,
      "readonly": 0,
      "devpathtype": 0,
      "devpath": ".",
      "sortmode": 0,
      "viewmode": 0,
      "includepackages": 0
    },
    "dependency_cache": [
      {
        "name": "ecrig_bridge.js",
        "type": "TEXT",
        "implicit": 1
      },
      {
        "name": "ecrig_tuner_ui.js",
        "type": "TEXT",
        "implicit": 1
      }
    ]
  }
}