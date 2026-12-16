// Typeset the small Windows guide with the application's own icon, painting
// and demonstration panel. No user desktop, installed app or network needed.
// Compile with the .NET Framework csc command from docs/Windows开发说明-1.1.0.md.
using System;
using System.Drawing;
using System.Drawing.Drawing2D;
using System.Drawing.Imaging;
using System.Drawing.Text;
using System.IO;

class QuickStart {
    const int Width = 1080, Height = 1728;
    const string Ink = "132E50", Text = "334F70", Blue = "2062BF";
    static Graphics g;
    static Color ColorOf(string value) {
        return ColorTranslator.FromHtml("#" + value);
    }
    static GraphicsPath Box(float x,float y,float w,float h,float r) {
        GraphicsPath p=new GraphicsPath();
        float d=r*2;
        p.AddArc(x,y,d,d,180,90);
        p.AddArc(x+w-d,y,d,d,270,90);
        p.AddArc(x+w-d,y+h-d,d,d,0,90);
        p.AddArc(x,y+h-d,d,d,90,90);
        p.CloseFigure();
        return p;
    }
    static void Round(float x,float y,float w,float h,float r,string color) {
        using(var b=new SolidBrush(ColorOf(color)))
        using(var path=Box(x,y,w,h,r)) g.FillPath(b,path);
    }
    static void Frame(float x,float y,float w,float h,float r,string color,float stroke) {
        using(var p=new Pen(ColorOf(color),stroke))
        using(var path=Box(x,y,w,h,r)) g.DrawPath(p,path);
    }
    static void Rule(float x,float y,float x2,float y2,float w,string col) {
        using(var p=new Pen(ColorOf(col),w)) {
            p.StartCap=p.EndCap=LineCap.Round;
            g.DrawLine(p,x,y,x2,y2);
        }
    }
    static void Circle(float x,float y,float r,string color) {
        using(var b=new SolidBrush(ColorOf(color)))g.FillEllipse(b,x-r,y-r,r*2,r*2);
    }
    // The anchor is the vertical center of the line. Fail the build when
    // a string no longer fits its space on the installed system font.
    static void Line(string s,float x,float cy,float size,string col,bool bold=false,
                     float limit=0,bool center=false) {
        using(var f=new Font("Microsoft YaHei UI",size,bold?FontStyle.Bold:FontStyle.Regular,GraphicsUnit.Pixel))
        using(var b=new SolidBrush(ColorOf(col)))
        using(var fmt=(StringFormat)StringFormat.GenericTypographic.Clone()) {
            fmt.Alignment=center?StringAlignment.Center:StringAlignment.Near;
            fmt.LineAlignment=StringAlignment.Center;
            fmt.FormatFlags|=StringFormatFlags.NoWrap;
            float w=g.MeasureString(s,f,9999,fmt).Width;
            if(limit>0 && w>limit)throw new Exception(s+" exceeds line by "+(w-limit));
            g.DrawString(s,f,b,new PointF(x,cy),fmt);
        }
    }
    static void Step(int num,float y,string title,string a,string b) {
        Circle(116,y-40,32,Blue);
        Line(num.ToString(),116,y-40,34,"FFFFFF",true,60,true);
        Line(title,176,y-42,39,Ink,true,604);
        Line(a,176,y+12,31,Text,false,618);
        Line(b,176,y+55,31,Text,false,618);
    }
    static void Archive(float x,float y) {
        Round(x+3,y+19,123,82,12,"E7AE53");
        Round(x,y,59,38,10,"FFC34F");
        Round(x,y+15,126,75,10,"F3A334");
        Round(x+6,y+23,114,59,6,"FFF1C2");
        Round(x-3,y+32,132,66,9,"F7AB35");
        Round(x-3,y+27,132,66,9,"FFD064");
        for(int i=0;i<6;++i)Round(x+70+(i%2)*8,y+27+i*7,9,6,1,"845B32");
        Round(x+68,y+69,21,17,5,"825A36");
        Round(x+73,y+74,11,6,2,"FFDB78");
    }
    static void Keyboard(float x,float y) {
        foreach(int dx in new int[]{0,117}) {
            Round(x+dx,y+5,74,69,13,"BBD1ED");
            Round(x+dx,y,74,69,13,"F4F8FF");
            Frame(x+dx,y,74,69,13,"A5C2E9",2.5f);
        }
        for(int i=0;i<2;i++) for(int j=0;j<2;j++)
            Round(x+18+i*21,y+16+j*21,18,18,1,Blue);
        Line("+",x+96,y+32,33,"7794B8",true,38,true);
        Line("D",x+154,y+34,39,Blue,true,60,true);
    }
    static void Pointer(float x,float y,float w,float h,string color) {
        Frame(x,y,w,h,10,color,4);
        Rule(x+w,y+h/2,532,y+h/2,3,color);
        Circle(532,y+h/2,5.5f,color);
    }
    static int Main() {
        try { Render();return 0; }
        catch(Exception e) {
            Console.Error.WriteLine(e.GetType().Name);
            Console.Error.WriteLine(e.Message);
            return 1;
        }
    }
    static MemoryStream AppIcon() {
        // The Windows icon bundles several PNGs. Use the 128px entry.
        byte[] ico=File.ReadAllBytes("assets/snowrest.ico");
        for(int i=0;i<BitConverter.ToUInt16(ico,4);i++) {
            int pos=6+16*i;
            if(ico[pos]==128)return new MemoryStream(ico,BitConverter.ToInt32(ico,pos+12),
                                                     BitConverter.ToInt32(ico,pos+8),false);
        }
        throw new InvalidDataException("No 128px app icon");
    }
    static void Render() {
        Directory.CreateDirectory("docs/images");
        using(var page=new Bitmap(Width,Height,PixelFormat.Format24bppRgb))
        using(var draw=Graphics.FromImage(page))
        using(var logo=AppIcon())
        using(var image=Image.FromStream(logo))
        using(var art=Image.FromFile("assets/winter.png"))
        using(var panel=Image.FromFile("docs/images/panel.png")) {
            g=draw;
            g.SmoothingMode=SmoothingMode.AntiAlias;
            g.InterpolationMode=InterpolationMode.HighQualityBicubic;
            g.PixelOffsetMode=PixelOffsetMode.HighQuality;
            g.TextRenderingHint=TextRenderingHint.AntiAliasGridFit;
            g.Clear(ColorOf("EFF5FC"));
            g.DrawImage(art,new Rectangle(-2,-2,1084,408));
            g.DrawImage(image,new Rectangle(67,49,57,57));
            Line("雪栖  Snowrest",142,78,33,"E3F2FF",true);
            Line("三步让桌面下雪",64,171,66,"FFFFFF",true,590);
            Line("Windows 10 / 11",69,253,31,"DCEEFF",true);
            Round(39,338,1002,569,34,"DFEAF7");
            Round(39,330,1002,569,34,"FFFFFF");
            Step(1,426,"先解压","用鼠标右键点下载的压缩包。","选「全部解压缩」，再点「提取」。");
            Archive(840,377);
            Rule(93,520,989,520,2,"E4ECF6");
            Step(2,614,"双击蓝色雪花图标","打开解压后的文件夹，双击 Snowrest。","文件名也可能显示为 Snowrest.exe。");
            g.DrawImage(image,new Rectangle(851,563,104,104));
            Rule(93,709,989,709,2,"E4ECF6");
            Step(3,802,"回到桌面看雪","按住键盘上的 Windows 键，再按 D。","雪栖打开后就会自动下雪。");
            Keyboard(806,768);

            const int px=62,py=953,pw=432,ph=620;
            Round(px-6,py-6,pw+12,ph+17,21,"DCE7F5");
            var state=g.Save();
            using(var mask=Box(px,py,pw,ph,16)) g.SetClip(mask);
            g.DrawImage(panel,new Rectangle(px,py,pw,ph));
            g.Restore(state);
            Line("常用操作",568,992,46,Ink,true,445);
            Pointer(319,1122,151,32,"7158BC");
            Line("换桌宠",568,1111,36,"6240A6",true,455);
            Line("点「冬日桌宠」，再选角色。",568,1163,30,Text,false,458);
            Pointer(89,1249,377,40,Blue);
            Line("在网页上也能看雪",568,1260,36,Blue,true,459);
            Line("打开「窗口前飘雪」开关。",568,1313,30,Text,false,458);
            Frame(145,1524,110,41,10,"CC7822",4);
            Rule(227,1524,227,1519,3,"CC7822");
            Rule(227,1519,513,1519,3,"CC7822");
            Rule(513,1519,513,1476,3,"CC7822");
            Rule(513,1476,532,1476,3,"CC7822");
            Circle(532,1476,5.5f,"CC7822");
            Line("扫掉积雪",568,1415,36,"A95B12",true,457);
            Line("点「扫帚扫雪」，在桌面",568,1467,30,Text,false,467);
            Line("按住鼠标左键拖动。",568,1509,30,Text,false,464);
            Line("按 Esc 键收起扫帚。",568,1551,30,Text,false,463);
            Round(43,1613,994,105,23,"193F6A");
            Line("点 × 只是收起，再双击 Snowrest 即可找回面板。",540,1644,30,"EFF7FF",false,940,true);
            Line("想完全关掉雪栖，点面板左下角的「退出」。",540,1687,30,"FFFFFF",true,937,true);
            page.Save("docs/images/quickstart.png",ImageFormat.Png);
        }
    }
}
