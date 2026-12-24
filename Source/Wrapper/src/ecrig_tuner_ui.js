// SPDX-License-Identifier: AGPL-3.0-only
autowatch = 0;
inlets = 1;
outlets = 0;
mgraphics.init();
mgraphics.relative_coords = 0;
mgraphics.autofill = 0;
var hz = 0, cents = 0, note = "\u2014", active = false, loaded = false, muted = false;
var noiseLevel=0, whisperLevel=0;
function display(f, c, n, valid, ready, mute, noise, whisper) {
    hz = f; cents = c; note = n; active = !!valid; loaded = !!ready; muted = !!mute;
    noiseLevel=noise||0;whisperLevel=whisper||0;
    mgraphics.redraw();
}
function text(s, x, y, size, color, bold, centered, italic) {
    mgraphics.set_source_rgba(color);
    mgraphics.select_font_face("Helvetica Neue", italic ? "italic" : "normal", bold ? "bold" : "normal");
    mgraphics.set_font_size(size);
    if(centered)x-=mgraphics.text_measure(s)[0]/2;
    mgraphics.move_to(x, y); mgraphics.show_text(s);
}
function line(x, y, xx, yy, width, color) {
    mgraphics.set_source_rgba(color); mgraphics.set_line_width(width);
    mgraphics.move_to(x, y); mgraphics.line_to(xx, yy); mgraphics.stroke();
}
function paint() {
    var g = mgraphics, ivory = [.937,.929,.890,1], dim = [.69,.73,.68,1];
    var good = [.725,.949,.667,1], amber = [1,.820,.541,1];
    var accent = active ? (Math.abs(cents) < 3 ? good : amber) : dim;
    // Same charcoal panel, ivory type and silver bezel as Easy Rig AU 0.2.2.
    g.set_source_rgba(.220,.227,.224,1);g.paint();
    g.set_source_rgba(.725,.725,.678,1);g.set_line_width(1.2);
    g.rectangle_rounded(1.5,1.5,377,166,5,5);g.stroke();
    var panel=g.pattern_create_linear(0,5,0,164);
    panel.add_color_stop_rgba(0,.125,.137,.137,1);
    panel.add_color_stop_rgba(1,.063,.075,.075,1);
    g.set_source(panel);g.rectangle_rounded(5,5,370,159,3,3);g.fill();
    text("ECRig",15,25,20,ivory,false,false,true);
    text("Noise",96,14,10,ivory,true,true);
    text("Whisper",169,14,10,ivory,true,true);
    text(loaded?noiseLevel.toFixed(2):"\u2014",96,27,10,noiseLevel?good:dim,false,true);
    text(loaded?whisperLevel.toFixed(2):"\u2014",169,27,10,whisperLevel?good:dim,false,true);
    line(13,34,367,34,.65,[.408,.443,.408,1]);
    g.set_source_rgba(.027,.051,.035,1);g.rectangle_rounded(12,40,356,88,4,4);g.fill();
    g.set_source_rgba(.357,.420,.361,1);g.set_line_width(.7);
    g.rectangle_rounded(12.5,40.5,355,87,4,4);g.stroke();
    text(active ? note : "\u2014",65,91,46,active && Math.abs(cents)<3 ? good : ivory,true,true);
    text(active ? hz.toFixed(1)+" Hz" : "\u2014 Hz",65,115,11.5,dim,false,true);
    line(119,50,119,118,.55,[.43,.48,.43,1]);
    var zero=246, scale=2.1;
    // Center measured text on the same axis as the meter's zero tick.
    var readout=active?(cents>=0?"+":"")+cents.toFixed(1)+" cents":"\u2014";
    text(loaded?readout:"AU not loaded",zero,70,loaded?22:13,accent,true,true);
    g.set_source_rgba(.620,.902,.627,.18);g.rectangle_rounded(zero-3*scale,79,6*scale,27,2,2);g.fill();
    line(zero-50*scale,94,zero+50*scale,94,1.2,dim);
    for(var t=-50;t<=50;t+=5) {
        var x=zero+t*scale, h=t%25===0?12:(t%10===0?8:4);
        line(x,94-h/2,x,94+h/2,t===0?1.8:1,t===0?ivory:dim);
    }
    for(var i=0;i<5;i++) text(["\u221250","\u221225","0","+25","+50"][i],zero+(i-2)*52.5,117,9,dim,false,true);
    if(active) {
        var needle=zero+Math.max(-50,Math.min(50,cents))*scale;
        g.set_source_rgba(accent);g.move_to(needle-5,77);g.line_to(needle+5,77);g.line_to(needle,86);g.close_path();g.fill();
        line(needle,85,needle,102,2.4,accent);
    }
    line(13,135,367,135,.65,[.408,.443,.408,1]);
    text("Offset",14,155,10.5,ivory,false);
}
