// WRLDi486 asset generator: pixel-art icons, system bitmaps, wallpapers, boot screen.
using System;
using System.IO;
using System.Drawing;
using System.Drawing.Imaging;
using System.Collections.Generic;

public static class Pal
{
    public static readonly int[,] C = {
        {0,0,0},{0,0,128},{0,128,0},{0,128,128},{128,0,0},{128,0,128},{128,128,0},{192,192,192},
        {128,128,128},{0,0,255},{0,255,0},{0,255,255},{255,0,0},{255,0,255},{255,255,0},{255,255,255}};
    public const int K = 0, B = 1, G = 2, T = 3, R = 4, P = 5, O = 6, S = 7, D = 8, b = 9, g = 10, c = 11, r = 12, m = 13, y = 14, W = 15, X = 255;
    public static int FromChar(char ch)
    {
        switch (ch)
        {
            case 'K': return 0; case 'B': return 1; case 'G': return 2; case 'T': return 3;
            case 'R': return 4; case 'P': return 5; case 'O': return 6; case 'S': return 7;
            case 'D': return 8; case 'b': return 9; case 'g': return 10; case 'c': return 11;
            case 'r': return 12; case 'm': return 13; case 'y': return 14; case 'W': return 15;
        }
        return 255;
    }
}

public class Img
{
    public int W, H;
    public byte[] P;
    public Img(int w, int h) { W = w; H = h; P = new byte[w * h]; for (int i = 0; i < P.Length; i++) P[i] = 255; }
    public void Px(int x, int y, int c) { if (x >= 0 && y >= 0 && x < W && y < H) P[y * W + x] = (byte)c; }
    public int Get(int x, int y) { return (x >= 0 && y >= 0 && x < W && y < H) ? P[y * W + x] : 255; }
    public void Fill(int x, int y, int w, int h, int c) { for (int j = y; j < y + h; j++) for (int i = x; i < x + w; i++) Px(i, j, c); }
    public void Rect(int x, int y, int w, int h, int c) { HL(x, y, w, c); HL(x, y + h - 1, w, c); VL(x, y, h, c); VL(x + w - 1, y, h, c); }
    public void Box(int x, int y, int w, int h, int fill, int line) { Fill(x, y, w, h, fill); Rect(x, y, w, h, line); }
    public void HL(int x, int y, int w, int c) { for (int i = 0; i < w; i++) Px(x + i, y, c); }
    public void VL(int x, int y, int h, int c) { for (int i = 0; i < h; i++) Px(x, y + i, c); }
    public void Line(int x0, int y0, int x1, int y1, int c)
    {
        int dx = Math.Abs(x1 - x0), sx = x0 < x1 ? 1 : -1, dy = -Math.Abs(y1 - y0), sy = y0 < y1 ? 1 : -1, err = dx + dy;
        for (;;) { Px(x0, y0, c); if (x0 == x1 && y0 == y1) break; int e2 = 2 * err; if (e2 >= dy) { err += dy; x0 += sx; } if (e2 <= dx) { err += dx; y0 += sy; } }
    }
    bool InE(int px, int py, double cx, double cy, double rx, double ry) { double dx = (px + 0.5 - cx) / rx, dy = (py + 0.5 - cy) / ry; return dx * dx + dy * dy <= 1.0; }
    public void Ell(int x, int y, int w, int h, int fill, int line)
    {
        double cx = x + w / 2.0, cy = y + h / 2.0, rx = w / 2.0, ry = h / 2.0;
        for (int j = y; j < y + h; j++) for (int i = x; i < x + w; i++)
            {
                if (!InE(i, j, cx, cy, rx, ry)) continue;
                bool edge = !InE(i - 1, j, cx, cy, rx, ry) || !InE(i + 1, j, cx, cy, rx, ry) || !InE(i, j - 1, cx, cy, rx, ry) || !InE(i, j + 1, cx, cy, rx, ry);
                if (edge && line != 255) Px(i, j, line); else if (fill != 255) Px(i, j, fill);
            }
    }
    public void Poly(int c, params int[] xy)
    {
        int n = xy.Length / 2, ymin = 999, ymax = -999;
        for (int i = 0; i < n; i++) { ymin = Math.Min(ymin, xy[i * 2 + 1]); ymax = Math.Max(ymax, xy[i * 2 + 1]); }
        for (int y = ymin; y <= ymax; y++)
        {
            List<double> xs = new List<double>();
            for (int i = 0; i < n; i++)
            {
                int j = (i + 1) % n; double x0 = xy[i * 2], y0 = xy[i * 2 + 1], x1 = xy[j * 2], y1 = xy[j * 2 + 1];
                if (y0 == y1) continue;
                double yy = y + 0.5;
                if ((yy >= Math.Min(y0, y1)) && (yy < Math.Max(y0, y1))) xs.Add(x0 + (yy - y0) * (x1 - x0) / (y1 - y0));
            }
            xs.Sort();
            for (int k = 0; k + 1 < xs.Count; k += 2) for (int x = (int)Math.Round(xs[k]); x < (int)Math.Round(xs[k + 1]); x++) Px(x, y, c);
        }
    }
    public void PolyLine(int c, params int[] xy) { int n = xy.Length / 2; for (int i = 0; i < n; i++) { int j = (i + 1) % n; Line(xy[i * 2], xy[i * 2 + 1], xy[j * 2], xy[j * 2 + 1], c); } }
    public void Dith(int x, int y, int w, int h, int c1, int c2) { for (int j = y; j < y + h; j++) for (int i = x; i < x + w; i++) Px(i, j, ((i + j) & 1) == 0 ? c1 : c2); }
    public void Art(int x, int y, params string[] rows)
    {
        for (int j = 0; j < rows.Length; j++) for (int i = 0; i < rows[j].Length; i++) { int c = Pal.FromChar(rows[j][i]); if (c != 255) Px(x + i, y + j, c); }
    }
    public void Outline(int c)
    {
        byte[] q = (byte[])P.Clone();
        for (int y = 0; y < H; y++) for (int x = 0; x < W; x++)
            {
                if (q[y * W + x] != 255) continue;
                bool n = false;
                for (int k = 0; k < 4; k++)
                {
                    int xx = x + (k == 0 ? -1 : k == 1 ? 1 : 0), yy = y + (k == 2 ? -1 : k == 3 ? 1 : 0);
                    if (xx >= 0 && yy >= 0 && xx < W && yy < H && q[yy * W + xx] != 255 && q[yy * W + xx] != c) n = true;
                }
                if (n) P[y * W + x] = (byte)c;
            }
    }
    public void Text(int x, int y, string s, int c) { Font5.Draw(this, x, y, s, c); }
    public void Save(string path, bool trans)
    {
        int bpp = trans ? 8 : 4;
        int stride = ((W * bpp + 31) / 32) * 4;
        int ncol = trans ? 256 : 16;
        using (BinaryWriter w = new BinaryWriter(File.Create(path)))
        {
            int off = 14 + 40 + ncol * 4;
            w.Write((byte)'B'); w.Write((byte)'M'); w.Write(off + stride * H); w.Write(0); w.Write(off);
            w.Write(40); w.Write(W); w.Write(H); w.Write((short)1); w.Write((short)bpp); w.Write(0); w.Write(stride * H);
            w.Write(2835); w.Write(2835); w.Write(ncol); w.Write(ncol);
            for (int i = 0; i < ncol; i++)
            {
                if (i < 16) { w.Write((byte)Pal.C[i, 2]); w.Write((byte)Pal.C[i, 1]); w.Write((byte)Pal.C[i, 0]); }
                else if (i == 255) { w.Write((byte)255); w.Write((byte)0); w.Write((byte)255); }
                else { w.Write((byte)0); w.Write((byte)0); w.Write((byte)0); }
                w.Write((byte)0);
            }
            byte[] row = new byte[stride];
            for (int y = H - 1; y >= 0; y--)
            {
                Array.Clear(row, 0, stride);
                for (int x = 0; x < W; x++)
                {
                    int c = P[y * W + x];
                    if (!trans) { if (c == 255) c = 15; if ((x & 1) == 0) row[x >> 1] |= (byte)(c << 4); else row[x >> 1] |= (byte)c; }
                    else row[x] = (byte)c;
                }
                w.Write(row);
            }
        }
    }
}

// tiny 3x5 pixel font for lettering inside icons
public static class Font5
{
    static Dictionary<char, string[]> g = new Dictionary<char, string[]>();
    static Font5()
    {
        Add('0', "###", "#.#", "#.#", "#.#", "###"); Add('1', ".#.", "##.", ".#.", ".#.", "###");
        Add('2', "##.", "..#", ".#.", "#..", "###"); Add('3', "##.", "..#", ".#.", "..#", "##.");
        Add('4', "#.#", "#.#", "###", "..#", "..#"); Add('5', "###", "#..", "##.", "..#", "##.");
        Add('6', ".##", "#..", "###", "#.#", "###"); Add('7', "###", "..#", ".#.", ".#.", ".#.");
        Add('8', "###", "#.#", "###", "#.#", "###"); Add('9', "###", "#.#", "###", "..#", "##.");
        Add('A', ".#.", "#.#", "###", "#.#", "#.#"); Add('B', "##.", "#.#", "##.", "#.#", "##.");
        Add('C', ".##", "#..", "#..", "#..", ".##"); Add('D', "##.", "#.#", "#.#", "#.#", "##.");
        Add('E', "###", "#..", "##.", "#..", "###"); Add('F', "###", "#..", "##.", "#..", "#..");
        Add('I', "###", ".#.", ".#.", ".#.", "###"); Add('M', "#.#", "###", "###", "#.#", "#.#");
        Add('O', ".#.", "#.#", "#.#", "#.#", ".#."); Add('P', "##.", "#.#", "##.", "#..", "#..");
        Add('S', ".##", "#..", ".#.", "..#", "##."); Add('T', "###", ".#.", ".#.", ".#.", ".#.");
        Add('W', "#.#", "#.#", "###", "###", "#.#"); Add('R', "##.", "#.#", "##.", "#.#", "#.#");
        Add('L', "#..", "#..", "#..", "#..", "###"); Add('N', "#.#", "###", "###", "###", "#.#");
        Add(':', "...", ".#.", "...", ".#.", "..."); Add('\\', "#..", "#..", ".#.", "..#", "..#");
        Add('>', "#..", ".#.", "..#", ".#.", "#.."); Add('_', "...", "...", "...", "...", "###");
        Add('?', "##.", "..#", ".#.", "...", ".#."); Add('!', ".#.", ".#.", ".#.", "...", ".#.");
        Add('.', "...", "...", "...", "...", ".#."); Add(' ', "...", "...", "...", "...", "...");
        Add('a', "...", ".##", "#.#", "#.#", ".##"); Add('-', "...", "...", "###", "...", "...");
    }
    static void Add(char c, params string[] r) { g[c] = r; }
    public static void Draw(Img im, int x, int y, string s, int c)
    {
        foreach (char ch in s)
        {
            string[] r; if (!g.TryGetValue(ch, out r)) { x += 4; continue; }
            for (int j = 0; j < 5; j++) for (int i = 0; i < 3; i++) if (r[j][i] == '#') im.Px(x + i, y + j, c);
            x += 4;
        }
    }
}

public static class Icons
{
    const int K = 0, B = 1, G = 2, T = 3, R = 4, P = 5, O = 6, S = 7, D = 8, b = 9, g = 10, c = 11, r = 12, m = 13, y = 14, W = 15, X = 255;

    static Img N() { return new Img(32, 32); }

    static void Monitor(Img i, int x, int yy, int scr)
    {
        i.Box(x, yy, 22, 17, S, K);
        i.HL(x + 1, yy + 1, 20, W); i.VL(x + 1, yy + 1, 15, W);
        i.Box(x + 3, yy + 2, 16, 12, scr, K);
        i.Box(x + 6, yy + 17, 10, 2, S, K);
        i.Box(x + 2, yy + 19, 18, 3, S, K);
    }

    public static Img App()
    {
        Img i = N();
        i.Box(2, 4, 28, 24, W, K);
        i.Fill(3, 5, 26, 4, B); i.HL(3, 9, 26, K);
        i.Box(3, 5, 4, 4, S, K); i.Fill(4, 7, 2, 1, W);
        i.Box(25, 5, 4, 4, S, K);
        i.HL(4, 11, 6, D); i.HL(12, 11, 6, D);
        i.Fill(5, 14, 22, 11, c); i.Rect(5, 14, 22, 11, D);
        return i;
    }

    public static Img Group()
    {
        Img i = N();
        i.Box(1, 3, 30, 26, W, K);
        i.Fill(2, 4, 28, 4, c); i.HL(2, 8, 28, K);
        i.Box(2, 4, 4, 4, S, K);
        i.Box(6, 12, 6, 5, y, K); i.Box(14, 12, 6, 5, r, K); i.Box(22, 12, 6, 5, b, K);
        i.Box(6, 20, 6, 5, g, K); i.Box(14, 20, 6, 5, m, K); i.Box(22, 20, 6, 5, T, K);
        return i;
    }

    public static Img Progman()
    {
        Img i = N();
        i.Box(4, 1, 26, 20, W, K); i.Fill(5, 2, 24, 3, B); i.HL(5, 5, 24, K);
        i.Box(1, 9, 26, 21, W, K); i.Fill(2, 10, 24, 3, b); i.HL(2, 13, 24, K);
        i.Box(4, 16, 5, 5, y, K); i.Box(11, 16, 5, 5, r, K); i.Box(18, 16, 5, 5, g, K);
        i.Box(4, 23, 5, 5, c, K); i.Box(11, 23, 5, 5, m, K); i.Box(18, 23, 5, 5, b, K);
        return i;
    }

    public static Img Winfile()
    {
        Img i = N();
        i.Poly(O, 7, 4, 25, 4, 29, 0, 11, 0);
        i.PolyLine(K, 7, 4, 25, 4, 29, 0, 11, 0);
        i.Poly(O, 25, 4, 29, 0, 29, 27, 25, 31);
        i.PolyLine(K, 25, 4, 29, 0, 29, 27, 25, 31);
        i.Box(7, 4, 19, 28, y, K);
        i.Box(9, 7, 15, 10, y, K); i.HL(10, 8, 13, W); i.Box(13, 11, 7, 3, O, K);
        i.Box(9, 19, 15, 10, y, K); i.HL(10, 20, 13, W); i.Box(13, 23, 7, 3, O, K);
        return i;
    }

    public static Img Control()
    {
        Img i = N();
        Monitor(i, 8, 6, B);
        i.Fill(12, 9, 5, 4, r); i.Fill(17, 9, 5, 4, y); i.Fill(12, 13, 5, 3, g); i.Fill(17, 13, 5, 3, b);
        i.Ell(0, 0, 12, 12, W, K);
        i.Line(6, 6, 6, 2, K); i.Line(6, 6, 9, 6, K);
        return i;
    }

    public static Img Notepad()
    {
        Img i = N();
        i.Box(5, 4, 22, 27, W, K);
        i.Fill(6, 5, 20, 3, b);
        for (int k = 0; k < 6; k++) { i.VL(8 + k * 3, 1, 5, K); i.Px(9 + k * 3, 1, S); }
        for (int k = 0; k < 7; k++) i.HL(7, 11 + k * 3, 18, k == 6 ? D : c);
        i.HL(7, 11, 12, K); i.HL(7, 14, 16, K); i.HL(7, 17, 9, K);
        i.VL(27, 5, 26, D); i.HL(6, 31, 22, D);
        return i;
    }

    public static Img Paint()
    {
        Img i = N();
        i.Ell(1, 6, 28, 22, y, K);
        i.Ell(4, 17, 6, 6, X, K); i.Fill(5, 18, 4, 4, X); i.Ell(4, 17, 6, 6, X, K);
        i.Ell(8, 9, 5, 5, r, K); i.Ell(14, 8, 5, 5, b, K); i.Ell(20, 10, 5, 5, g, K); i.Ell(20, 17, 5, 5, m, K);
        i.Line(30, 1, 15, 20, K); i.Line(31, 2, 16, 21, K); i.Line(30, 2, 16, 20, O);
        i.Poly(K, 13, 19, 17, 23, 13, 26, 10, 24); i.Px(13, 22, D);
        return i;
    }

    public static Img Charmap()
    {
        Img i = N();
        i.Box(1, 1, 30, 30, W, K);
        for (int k = 1; k < 5; k++) { i.VL(1 + k * 6, 1, 30, D); i.HL(1, 1 + k * 6, 30, D); }
        i.Box(8, 8, 17, 17, W, K);
        i.Art(10, 10,
            ".....KKK.....",
            "....KK.KK....",
            "...KK...KK...",
            "..KK.....KK..",
            "..KK.....KK..",
            "..KKKKKKKKK..",
            "..KK.....KK..",
            "..KK.....KK..",
            "..KK.....KK..",
            ".KKKK...KKKK.");
        i.Text(3, 3, "a", B); i.Text(26, 3, "1", B); i.Text(3, 26, "?", B); i.Text(27, 26, "!", B);
        return i;
    }

    public static Img Clock()
    {
        Img i = N();
        i.Ell(1, 1, 30, 30, S, K);
        i.Ell(4, 4, 24, 24, W, K);
        for (int k = 0; k < 12; k++)
        {
            double a = k * Math.PI / 6;
            int x = 16 + (int)Math.Round(Math.Sin(a) * 9.5) - 1, yy = 16 - (int)Math.Round(Math.Cos(a) * 9.5) - 1;
            i.Fill(x, yy, k % 3 == 0 ? 2 : 1, k % 3 == 0 ? 2 : 1, k % 3 == 0 ? B : K);
        }
        i.Line(15, 15, 15, 8, K); i.Line(16, 15, 16, 8, K);
        i.Line(15, 15, 21, 18, K); i.Line(15, 16, 21, 19, K);
        i.Line(16, 16, 11, 23, r);
        i.Fill(15, 15, 2, 2, K);
        return i;
    }

    public static Img Calendar()
    {
        Img i = N();
        i.Box(3, 4, 26, 26, W, K);
        i.Fill(4, 5, 24, 6, r); i.HL(4, 11, 24, K);
        for (int k = 0; k < 4; k++) { i.Box(7 + k * 6, 1, 2, 6, S, K); }
        for (int rr = 0; rr < 4; rr++) for (int cc = 0; cc < 6; cc++) i.Fill(5 + cc * 4, 14 + rr * 4, 2, 2, (rr == 2 && cc == 3) ? r : D);
        i.Text(11, 5, "31", W);
        i.VL(29, 5, 25, D); i.HL(4, 30, 26, D);
        return i;
    }

    static void CardFace(Img i, int x, int yy, int col, bool heart)
    {
        i.Box(x, yy, 15, 21, W, K);
        i.Px(x, yy, X); i.Px(x + 14, yy, X); i.Px(x, yy + 20, X); i.Px(x + 14, yy + 20, X);
        i.Text(x + 2, yy + 2, "A", col);
        if (heart) i.Art(x + 4, yy + 8, ".rr.rr.", "rrrrrrr", "rrrrrrr", ".rrrrr.", "..rrr..", "...r...");
        else i.Art(x + 4, yy + 8, "...K...", "..KKK..", ".KKKKK.", "KKKKKKK", ".KK.KK.", "...K...", "..KKK..");
    }

    public static Img Sol()
    {
        Img i = N();
        i.Box(2, 2, 15, 21, B, K);
        i.Px(2, 2, X); i.Px(16, 2, X); i.Px(2, 22, X); i.Px(16, 22, X);
        i.Dith(4, 4, 11, 17, b, B); i.Rect(4, 4, 11, 17, W);
        CardFace(i, 9, 6, K, false);
        CardFace(i, 16, 10, r, true);
        return i;
    }

    public static Img Mine()
    {
        Img i = N();
        i.Box(0, 0, 32, 32, S, D); i.HL(0, 0, 31, W); i.VL(0, 0, 31, W);
        i.Line(16, 4, 16, 27, K); i.Line(5, 16, 27, 16, K);
        i.Line(8, 8, 24, 24, K); i.Line(24, 8, 8, 24, K);
        i.Ell(8, 8, 17, 17, K, K);
        i.Fill(11, 11, 3, 3, W);
        return i;
    }

    public static Img Reversi()
    {
        Img i = N();
        i.Box(1, 1, 30, 30, G, K);
        for (int k = 1; k < 4; k++) { i.VL(1 + k * 7 + (k > 1 ? 1 : 0), 1, 30, K); i.HL(1, 1 + k * 7 + (k > 1 ? 1 : 0), 30, K); }
        i.Ell(3, 3, 6, 6, W, K); i.Ell(10, 10, 6, 6, K, K); i.Ell(17, 10, 6, 6, W, K);
        i.Ell(10, 17, 6, 6, W, K); i.Ell(17, 17, 6, 6, K, K); i.Ell(24, 24, 6, 6, K, K); i.Ell(24, 3, 6, 6, W, K);
        return i;
    }

    public static Img Hangman()
    {
        Img i = N();
        i.Fill(2, 28, 22, 3, O); i.Rect(2, 28, 22, 3, K);
        i.Fill(6, 2, 3, 26, O); i.Rect(6, 2, 3, 27, K);
        i.Fill(6, 2, 20, 3, O); i.Rect(6, 2, 20, 3, K);
        i.Line(9, 9, 14, 4, K);
        i.VL(22, 5, 4, D);
        i.Ell(19, 9, 7, 7, W, K);
        i.VL(22, 16, 7, K); i.Line(22, 18, 18, 21, K); i.Line(22, 18, 26, 21, K);
        i.Line(22, 22, 19, 27, K); i.Line(22, 22, 25, 27, K);
        return i;
    }

    public static Img Wolf()
    {
        Img i = N();
        i.Fill(0, 0, 32, 32, D);
        for (int rr = 0; rr < 8; rr++)
            for (int cc = -1; cc < 5; cc++)
            {
                int x = cc * 8 + ((rr & 1) != 0 ? 4 : 0), yy = rr * 4;
                i.Fill(x + 1, yy + 1, 7, 3, ((rr * 3 + cc) % 4 == 0) ? S : D);
                i.HL(x, yy, 8, K); i.VL(x, yy, 4, K);
            }
        i.Fill(10, 3, 12, 26, r); i.Rect(10, 3, 12, 26, K);
        i.Poly(r, 10, 29, 16, 24, 22, 29);
        i.Ell(11, 8, 10, 12, y, K);
        i.Art(12, 11, "K......K", "K......K", "K..KK..K", "K.K..K.K", "KK....KK", "K......K");
        i.Rect(0, 0, 32, 32, K);
        return i;
    }

    public static Img Dos()
    {
        Img i = N();
        i.Box(1, 3, 30, 26, S, K);
        i.Fill(2, 4, 28, 4, B); i.HL(2, 8, 28, K);
        i.Box(2, 4, 4, 4, S, K);
        i.Fill(3, 10, 26, 17, K);
        i.Text(4, 12, "C:\\>", W);
        i.HL(19, 16, 3, W);
        i.Text(4, 19, "DOS", S);
        return i;
    }

    public static Img DosApp()
    {
        Img i = N();
        i.Box(3, 5, 26, 22, K, S);
        i.Fill(4, 6, 24, 3, S);
        i.Text(6, 12, "C:\\_", W);
        i.HL(6, 20, 10, S);
        return i;
    }

    public static Img Tc()
    {
        Img i = N();
        i.Box(1, 2, 30, 28, B, K);
        i.Fill(2, 3, 28, 3, S);
        i.HL(3, 4, 3, K); i.HL(8, 4, 4, K); i.HL(14, 4, 3, K);
        i.Rect(3, 8, 26, 18, W);
        i.HL(5, 11, 12, y); i.HL(7, 14, 15, W); i.HL(7, 17, 10, W); i.HL(5, 20, 4, y); i.HL(5, 23, 16, c);
        i.Fill(2, 27, 28, 2, T);
        i.Text(19, 10, "TC", y);
        return i;
    }

    public static Img Sysinfo()
    {
        Img i = N();
        for (int k = 0; k < 6; k++) { i.Fill(7 + k * 4, 2, 2, 4, S); i.Fill(7 + k * 4, 26, 2, 4, S); i.Fill(2, 7 + k * 4, 4, 2, S); i.Fill(26, 7 + k * 4, 4, 2, S); }
        i.Box(5, 5, 22, 22, D, K);
        i.Box(8, 8, 16, 16, S, K);
        i.HL(9, 9, 14, W); i.VL(9, 9, 14, W);
        i.Text(10, 14, "486", K);
        return i;
    }

    public static Img Readme()
    {
        Img i = N();
        i.Box(3, 6, 20, 25, W, K);
        for (int k = 0; k < 6; k++) i.HL(6, 11 + k * 3, 13 - (k % 2) * 4, D);
        i.Line(29, 1, 14, 22, K); i.Line(30, 2, 15, 23, K);
        i.Line(30, 1, 15, 22, b); i.Line(29, 2, 14, 21, B);
        i.Poly(y, 13, 21, 16, 24, 11, 27);
        i.Px(11, 27, K); i.Px(12, 26, K);
        return i;
    }

    public static Img Taskman()
    {
        Img i = N();
        i.Box(1, 1, 22, 16, W, K); i.Fill(2, 2, 20, 3, D);
        i.Box(5, 8, 22, 16, W, K); i.Fill(6, 9, 20, 3, D);
        i.Box(9, 15, 22, 16, W, K); i.Fill(10, 16, 20, 3, B);
        i.Line(13, 22, 26, 22, D); i.Line(13, 25, 22, 25, D);
        return i;
    }

    static Img Balloon(string glyph, int col)
    {
        Img i = N();
        i.Ell(1, 1, 30, 24, W, K);
        i.Poly(W, 8, 20, 14, 23, 5, 31);
        i.Line(8, 22, 5, 30, K); i.Line(5, 30, 14, 24, K);
        i.Ell(1, 1, 30, 24, X, K);
        if (glyph == "?")
            i.Art(11, 4, "..KKKKK..", ".KK...KK.", ".KK...KK.", "......KK.", ".....KK..", "....KK...", "....KK...", "....KK...", ".........", "....KK...", "....KK...");
        else if (glyph == "!")
            i.Art(13, 3, ".KK.", "KKKK", "KKKK", ".KK.", ".KK.", ".KK.", ".KK.", ".KK.", "....", ".KK.", ".KK.", "....");
        else
            i.Art(13, 3, ".bb.", ".bb.", "....", "bbb.", ".bb.", ".bb.", ".bb.", ".bb.", ".bb.", "bbbb");
        return i;
    }

    public static Img Question() { return Balloon("?", K); }
    public static Img Exclam() { return Balloon("!", K); }
    public static Img Info() { return Balloon("i", b); }

    public static Img Stop()
    {
        Img i = N();
        i.Poly(r, 10, 1, 22, 1, 31, 10, 31, 22, 22, 31, 10, 31, 1, 22, 1, 10);
        i.PolyLine(K, 10, 1, 22, 1, 31, 10, 31, 22, 22, 31, 10, 31, 1, 22, 1, 10);
        i.PolyLine(W, 11, 3, 21, 3, 29, 11, 29, 21, 21, 29, 11, 29, 3, 21, 3, 11);
        i.Text(9, 14, "STOP", W);
        i.Text(10, 14, "STOP", W);
        return i;
    }

    public static Img CpColor()
    {
        Img i = N();
        i.Ell(2, 2, 18, 18, r, K); i.Ell(12, 2, 18, 18, g, K); i.Ell(7, 12, 18, 18, b, K);
        i.Ell(2, 2, 18, 18, X, K); i.Ell(12, 2, 18, 18, X, K);
        return i;
    }

    public static Img CpFonts()
    {
        Img i = N();
        i.Art(1, 3,
            ".....KKKK.......",
            "....KKKKKK......",
            "...KKK..KKK.....",
            "...KK....KK.....",
            "..KKK....KKK....",
            "..KKKKKKKKKK....",
            ".KKKKKKKKKKKK...",
            ".KK........KK...",
            "KKK........KKK..",
            "KK..........KK..",
            "KK..........KK..");
        i.Art(16, 12,
            "....rrrrr...",
            "...rr...rr..",
            ".........rr.",
            "....rrrrrrr.",
            "..rrr....rr.",
            ".rr......rr.",
            ".rr.....rrr.",
            "..rrrrrr.rrr");
        i.HL(1, 26, 30, B); i.HL(1, 28, 22, B);
        return i;
    }

    public static Img CpMouse()
    {
        Img i = N();
        i.Line(16, 0, 16, 6, K); i.Line(16, 0, 22, 0, K);
        i.Ell(7, 5, 18, 26, S, K);
        i.HL(8, 14, 16, K); i.VL(16, 6, 8, K);
        i.Fill(11, 8, 3, 4, W);
        return i;
    }

    public static Img CpDesk()
    {
        Img i = N();
        Monitor(i, 5, 4, T);
        i.Box(9, 7, 6, 4, W, K); i.Fill(10, 8, 4, 1, B);
        i.Box(14, 10, 6, 4, W, K); i.Fill(15, 11, 4, 1, B);
        return i;
    }

    public static Img CpKeyb()
    {
        Img i = N();
        i.Poly(S, 1, 24, 6, 12, 30, 12, 31, 24);
        i.PolyLine(K, 1, 24, 6, 12, 30, 12, 31, 24);
        i.Box(1, 24, 31, 4, D, K);
        for (int rr = 0; rr < 3; rr++) for (int k = 0; k < 7; k++) i.Fill(6 + k * 3 + (2 - rr) * 0 - rr, 14 + rr * 3, 2, 2, W);
        i.Fill(10, 22, 12, 1, W);
        return i;
    }

    public static Img CpDate()
    {
        Img i = Calendar();
        i.Ell(15, 15, 16, 16, W, K);
        i.Line(23, 23, 23, 18, K); i.Line(23, 23, 27, 23, K);
        return i;
    }

    public static Img CpSound()
    {
        Img i = N();
        i.Box(3, 11, 6, 10, S, K);
        i.Poly(S, 9, 11, 17, 3, 17, 29, 9, 21);
        i.PolyLine(K, 9, 11, 17, 3, 17, 29, 9, 21);
        i.Line(21, 11, 23, 16, K); i.Line(23, 16, 21, 21, K);
        i.Line(24, 7, 27, 16, K); i.Line(27, 16, 24, 25, K);
        i.Line(27, 4, 31, 16, b); i.Line(31, 16, 27, 28, b);
        return i;
    }

    public static Img CpPorts()
    {
        Img i = N();
        i.Poly(S, 2, 8, 30, 8, 26, 22, 6, 22);
        i.PolyLine(K, 2, 8, 30, 8, 26, 22, 6, 22);
        for (int k = 0; k < 5; k++) i.Fill(7 + k * 4, 11, 2, 2, K);
        for (int k = 0; k < 4; k++) i.Fill(9 + k * 4, 16, 2, 2, K);
        i.Line(16, 22, 16, 31, D);
        return i;
    }

    public static Img Setup()
    {
        Img i = N();
        Monitor(i, 9, 2, B);
        i.Text(13, 6, "W", W);
        i.Box(1, 14, 10, 17, W, K); i.Fill(2, 15, 8, 4, b); i.Fill(3, 22, 6, 6, S);
        return i;
    }

    public static Img Music()
    {
        Img i = N();
        // piano keys
        i.Box(1, 19, 30, 12, W, K);
        for (int k = 1; k < 7; k++) i.VL(1 + k * 4 + (k > 3 ? 1 : 0), 19, 12, K);
        foreach (int k in new int[] { 4, 8, 16, 20, 24 }) i.Fill(k, 19, 3, 7, K);
        // beamed eighth notes
        i.Ell(4, 12, 7, 5, b, K);
        i.Ell(17, 9, 7, 5, b, K);
        i.VL(10, 2, 12, K); i.VL(23, 1, 10, K);
        i.Poly(K, 10, 2, 23, 0, 23, 3, 10, 5);
        i.Px(5, 13, W); i.Px(18, 10, W);
        i.Ell(25, 2, 6, 6, y, K);
        i.Px(27, 3, W);
        return i;
    }

    public static Img SoundRec()
    {
        Img i = N();
        // desk microphone
        i.Ell(10, 1, 12, 16, S, K);
        for (int k = 0; k < 5; k++) i.HL(12, 4 + k * 2, 8, D);
        i.Px(13, 3, W); i.Px(13, 4, W);
        i.Line(7, 9, 7, 13, K); i.Line(24, 9, 24, 13, K);
        i.Line(7, 13, 11, 18, K); i.Line(24, 13, 20, 18, K); i.HL(11, 18, 10, K);
        i.Box(15, 18, 2, 7, D, K);
        i.Box(8, 25, 16, 4, S, K); i.HL(9, 26, 14, W);
        // red record dot
        i.Ell(23, 21, 8, 8, r, K); i.Px(25, 23, W);
        return i;
    }

    public static Img MPlayer()
    {
        Img i = N();
        // film reel
        i.Ell(1, 1, 22, 22, S, K);
        i.Ell(9, 9, 6, 6, K, K);
        foreach (int[] p in new int[][] { new int[] { 6, 4 }, new int[] { 14, 4 }, new int[] { 3, 10 }, new int[] { 17, 10 }, new int[] { 6, 16 }, new int[] { 14, 16 } })
            i.Ell(p[0], p[1], 5, 5, W, K);
        // film strip
        i.Fill(12, 22, 19, 7, K);
        for (int k = 0; k < 5; k++) { i.Fill(13 + k * 4, 23, 2, 1, W); i.Fill(13 + k * 4, 27, 2, 1, W); }
        // play button
        i.Ell(19, 10, 13, 13, G, K);
        i.Poly(W, 23, 13, 29, 16, 23, 20);
        return i;
    }

    public static Img Clipbrd()
    {
        Img i = N();
        i.Box(5, 4, 22, 27, O, K);
        i.Box(8, 8, 16, 20, W, K);
        i.Box(11, 1, 10, 6, S, K);
        for (int k = 0; k < 5; k++) i.HL(10, 11 + k * 3, 12, D);
        return i;
    }
}

public static class Small
{
    const int K = 0, D = 8, S = 7, W = 15, O = 6, y = 14, b = 9, B = 1, X = 255, r = 12, g = 10;
    public static Img Folder(bool open)
    {
        Img i = new Img(16, 14);
        if (!open)
        {
            i.Box(0, 2, 15, 11, y, K);
            i.Box(0, 0, 6, 3, y, K);
            i.HL(1, 3, 13, W); i.VL(1, 3, 9, W);
        }
        else
        {
            i.Box(0, 1, 13, 12, y, K);
            i.Box(0, 0, 6, 2, y, K);
            i.Poly(O, 3, 6, 16, 6, 13, 13, 0, 13);
            i.PolyLine(K, 3, 6, 15, 6, 12, 13, 0, 13);
        }
        return i;
    }
    public static Img Drive()
    {
        Img i = new Img(16, 14);
        i.Poly(S, 0, 6, 3, 2, 15, 2, 15, 6);
        i.PolyLine(K, 0, 6, 3, 2, 15, 2, 15, 6);
        i.Box(0, 6, 16, 6, S, K); i.HL(1, 7, 14, W);
        i.Fill(11, 8, 2, 2, g);
        return i;
    }
    public static Img Floppy()
    {
        Img i = new Img(16, 14);
        i.Poly(S, 0, 8, 3, 4, 15, 4, 15, 8);
        i.PolyLine(K, 0, 8, 3, 4, 15, 4, 15, 8);
        i.Box(0, 8, 16, 5, S, K); i.HL(4, 10, 8, K);
        return i;
    }
    public static Img File(int kind)
    {
        Img i = new Img(16, 16);
        if (kind == 1)
        {
            i.Box(1, 2, 14, 12, W, K); i.Fill(2, 3, 12, 3, B); i.HL(2, 6, 12, K);
            return i;
        }
        i.Poly(W, 2, 0, 10, 0, 14, 4, 14, 15, 2, 15);
        i.PolyLine(K, 2, 0, 10, 0, 14, 4, 14, 15, 2, 15);
        i.Line(10, 0, 10, 4, K); i.Line(10, 4, 14, 4, K);
        if (kind == 2) for (int k = 0; k < 4; k++) i.HL(4, 6 + k * 2, 8, D);
        return i;
    }
    public static Img UpDir()
    {
        Img i = Folder(false);
        i.Art(4, 4, "...K...", "..KKK..", ".KKKKK.", "...K...", "...KKK.");
        return i;
    }
}

public static class Wall
{
    const int K = 0, B = 1, G = 2, T = 3, R = 4, P = 5, O = 6, S = 7, D = 8, b = 9, g = 10, c = 11, r = 12, m = 13, y = 14, W = 15;
    public static Img Bricks()
    {
        Img i = new Img(64, 32);
        i.Fill(0, 0, 64, 32, R);
        for (int rr = 0; rr < 4; rr++)
        {
            i.HL(0, rr * 8 + 7, 64, S);
            for (int k = 0; k < 5; k++) i.VL((k * 16 + (rr % 2) * 8) % 64, rr * 8, 7, S);
            for (int k = 0; k < 4; k++) i.HL(((k * 16 + (rr % 2) * 8) + 1) % 64, rr * 8, 14, r);
        }
        return i;
    }
    public static Img Stars()
    {
        Img i = new Img(96, 96);
        Random rnd = new Random(7);
        i.Fill(0, 0, 96, 96, B);
        for (int k = 0; k < 50; k++) i.Px(rnd.Next(96), rnd.Next(96), k % 5 == 0 ? W : k % 2 == 0 ? S : b);
        for (int k = 0; k < 4; k++) { int x = rnd.Next(90) + 3, yy = rnd.Next(90) + 3; i.Px(x, yy, W); i.Px(x - 1, yy, S); i.Px(x + 1, yy, S); i.Px(x, yy - 1, S); i.Px(x, yy + 1, S); }
        return i;
    }
    public static Img Waves()
    {
        Img i = new Img(64, 32);
        i.Fill(0, 0, 64, 32, T);
        for (int x = 0; x < 64; x++)
        {
            int yy = (int)Math.Round(8 + 4 * Math.Sin(x * Math.PI / 16));
            i.Px(x, yy, c); i.Px(x, yy + 1, W);
            int y2 = (int)Math.Round(24 + 4 * Math.Sin((x + 16) * Math.PI / 16));
            i.Px(x, y2, c); i.Px(x, y2 + 1, b);
        }
        return i;
    }
    public static Img Checkers()
    {
        Img i = new Img(32, 32);
        for (int yy = 0; yy < 32; yy++) for (int x = 0; x < 32; x++) i.Px(x, yy, (((x / 16) + (yy / 16)) & 1) != 0 ? S : W);
        return i;
    }
    public static Img Leaves()
    {
        Img i = new Img(64, 64);
        Random rnd = new Random(3);
        i.Fill(0, 0, 64, 64, G);
        for (int k = 0; k < 14; k++)
        {
            int x = rnd.Next(64), yy = rnd.Next(64), col = k % 3 == 0 ? g : k % 3 == 1 ? O : y;
            i.Ell(x - 4, yy - 2, 9, 5, col, K);
            i.Line(x - 3, yy, x + 3, yy, K);
        }
        return i;
    }
    public static Img Castle()
    {
        Img i = new Img(80, 60);
        i.Fill(0, 0, 80, 60, b);
        i.Fill(0, 40, 80, 20, G);
        i.Fill(20, 18, 40, 24, S); i.Rect(20, 18, 40, 24, K);
        i.Fill(14, 10, 12, 32, S); i.Rect(14, 10, 12, 32, K);
        i.Fill(54, 10, 12, 32, S); i.Rect(54, 10, 12, 32, K);
        for (int k = 0; k < 3; k++) { i.Fill(14 + k * 4, 7, 3, 3, S); i.Fill(54 + k * 4, 7, 3, 3, S); }
        i.Fill(35, 30, 10, 12, K);
        i.Fill(18, 16, 3, 4, K); i.Fill(58, 16, 3, 4, K);
        i.Poly(r, 19, 1, 26, 4, 19, 6); i.VL(19, 1, 9, K);
        return i;
    }
    public static Img Argyle()
    {
        Img i = new Img(32, 32);
        i.Fill(0, 0, 32, 32, P);
        i.Poly(m, 16, 0, 32, 16, 16, 32, 0, 16);
        i.Line(0, 0, 31, 31, W); i.Line(31, 0, 0, 31, W);
        return i;
    }
}

public static class Photo
{
    static int[] Read(string path, int w, int h)
    {
        using (Bitmap src = new Bitmap(path))
        using (Bitmap bm = new Bitmap(w, h, PixelFormat.Format24bppRgb))
        {
            using (Graphics gr = Graphics.FromImage(bm))
            {
                gr.InterpolationMode = System.Drawing.Drawing2D.InterpolationMode.HighQualityBicubic;
                gr.DrawImage(src, 0, 0, w, h);
            }
            int[] px = new int[w * h * 3];
            for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) { Color c = bm.GetPixel(x, y); px[(y * w + x) * 3] = c.R; px[(y * w + x) * 3 + 1] = c.G; px[(y * w + x) * 3 + 2] = c.B; }
            return px;
        }
    }

    static byte[] Dither(int[] px, int w, int h, int[,] pal, int n)
    {
        double[] e = new double[px.Length];
        for (int i = 0; i < px.Length; i++) e[i] = px[i];
        byte[] o = new byte[w * h];
        for (int y = 0; y < h; y++)
            for (int x = 0; x < w; x++)
            {
                int i3 = (y * w + x) * 3;
                double r = Math.Max(0, Math.Min(255, e[i3])), g = Math.Max(0, Math.Min(255, e[i3 + 1])), b = Math.Max(0, Math.Min(255, e[i3 + 2]));
                int best = 0; double bd = 1e18;
                for (int k = 0; k < n; k++)
                {
                    double dr = r - pal[k, 0], dg = g - pal[k, 1], db = b - pal[k, 2];
                    double d = dr * dr * 0.3 + dg * dg * 0.59 + db * db * 0.11;
                    if (d < bd) { bd = d; best = k; }
                }
                o[y * w + x] = (byte)best;
                double[] er = { r - pal[best, 0], g - pal[best, 1], b - pal[best, 2] };
                for (int ch = 0; ch < 3; ch++)
                {
                    double q = er[ch] * 0.85;
                    if (x + 1 < w) e[i3 + 3 + ch] += q * 7 / 16;
                    if (y + 1 < h)
                    {
                        if (x > 0) e[i3 + w * 3 - 3 + ch] += q * 3 / 16;
                        e[i3 + w * 3 + ch] += q * 5 / 16;
                        if (x + 1 < w) e[i3 + w * 3 + 3 + ch] += q * 1 / 16;
                    }
                }
            }
        return o;
    }

    static void Save4(string path, int w, int h, byte[] idx, int[,] pal)
    {
        int stride = ((w * 4 + 31) / 32) * 4;
        using (BinaryWriter bw = new BinaryWriter(File.Create(path)))
        {
            bw.Write((byte)'B'); bw.Write((byte)'M'); bw.Write(118 + stride * h); bw.Write(0); bw.Write(118);
            bw.Write(40); bw.Write(w); bw.Write(h); bw.Write((short)1); bw.Write((short)4); bw.Write(0); bw.Write(stride * h);
            bw.Write(2835); bw.Write(2835); bw.Write(16); bw.Write(16);
            for (int i = 0; i < 16; i++) { bw.Write((byte)pal[i, 2]); bw.Write((byte)pal[i, 1]); bw.Write((byte)pal[i, 0]); bw.Write((byte)0); }
            byte[] row = new byte[stride];
            for (int y = h - 1; y >= 0; y--)
            {
                Array.Clear(row, 0, stride);
                for (int x = 0; x < w; x++) { int c = idx[y * w + x]; if ((x & 1) == 0) row[x >> 1] |= (byte)(c << 4); else row[x >> 1] |= (byte)c; }
                bw.Write(row);
            }
        }
    }

    // 16-colour boot screen with an optimised palette (k-means) and Floyd-Steinberg dithering
    public static void Boot(string src, string dst)
    {
        int w = 640, h = 480;
        int[] px = Read(src, w, h);
        int n = 16;
        double[,] cen = new double[n, 3];
        Random rnd = new Random(1);
        List<int> samp = new List<int>();
        for (int i = 0; i < w * h; i += 7) samp.Add(i);
        cen[0, 0] = 0; cen[0, 1] = 0; cen[0, 2] = 0;
        for (int k = 1; k < n; k++)
        {
            double best = -1; int bi = 0;
            foreach (int s in samp)
            {
                double md = 1e18;
                for (int j = 0; j < k; j++)
                {
                    double dr = px[s * 3] - cen[j, 0], dg = px[s * 3 + 1] - cen[j, 1], db = px[s * 3 + 2] - cen[j, 2];
                    md = Math.Min(md, dr * dr + dg * dg + db * db);
                }
                if (md > best) { best = md; bi = s; }
            }
            cen[k, 0] = px[bi * 3]; cen[k, 1] = px[bi * 3 + 1]; cen[k, 2] = px[bi * 3 + 2];
        }
        for (int it = 0; it < 20; it++)
        {
            double[,] sum = new double[n, 3]; int[] cnt = new int[n];
            foreach (int s in samp)
            {
                int bk = 0; double bd = 1e18;
                for (int k = 0; k < n; k++)
                {
                    double dr = px[s * 3] - cen[k, 0], dg = px[s * 3 + 1] - cen[k, 1], db = px[s * 3 + 2] - cen[k, 2];
                    double d = dr * dr + dg * dg + db * db;
                    if (d < bd) { bd = d; bk = k; }
                }
                sum[bk, 0] += px[s * 3]; sum[bk, 1] += px[s * 3 + 1]; sum[bk, 2] += px[s * 3 + 2]; cnt[bk]++;
            }
            for (int k = 1; k < n; k++) if (cnt[k] > 0) { cen[k, 0] = sum[k, 0] / cnt[k]; cen[k, 1] = sum[k, 1] / cnt[k]; cen[k, 2] = sum[k, 2] / cnt[k]; }
        }
        int[,] pal = new int[16, 3];
        for (int k = 0; k < 16; k++) for (int ch = 0; ch < 3; ch++) pal[k, ch] = (int)Math.Round(cen[k, ch]) & 0xFC;
        Save4(dst, w, h, Dither(px, w, h, pal, 16), pal);
    }

    public static void Vga(string src, string dst, int w, int h)
    {
        int[] px = Read(src, w, h);
        int[,] pal = new int[16, 3];
        for (int k = 0; k < 16; k++) for (int ch = 0; ch < 3; ch++) pal[k, ch] = Pal.C[k, ch];
        Save4(dst, w, h, Dither(px, w, h, pal, 16), pal);
    }

    public static void Png(string bmp, string png)
    {
        using (Image im = Image.FromFile(bmp)) im.Save(png, ImageFormat.Png);
    }
}

public static class Wfn
{
    // compiles ASSETS\SANS.TXT into the WRLD bitmap font format (WFN1, 14 rows, 2 bytes per row)
    public static void Build(string txt, string outp)
    {
        int h = 14, asc = 10;
        byte[] wid = new byte[256];
        byte[,] bits = new byte[256, h * 2];
        foreach (string raw in File.ReadAllLines(txt))
        {
            string line = raw.Trim();
            if (line.Length == 0 || line.StartsWith("# ") && line.Length > 2 && line[2] != '.' && line[2] != '#') { if (line.StartsWith("# WRLD") || line.StartsWith("# Format")) continue; }
            if (line.StartsWith("# WRLD") || line.StartsWith("# Format")) continue;
            string[] t = line.Split(new char[] { ' ' }, StringSplitOptions.RemoveEmptyEntries);
            if (t.Length < 10) continue;
            int ch = t[0] == "space" ? 32 : t[0][0];
            int w = t[1].Length;
            for (int r = 0; r + 1 < t.Length && r < 11; r++)
            {
                string row = t[r + 1];
                int v = 0;
                for (int i = 0; i < row.Length && i < 16; i++) if (row[i] == '#') v |= 0x8000 >> i;
                bits[ch, (1 + r) * 2] = (byte)(v >> 8);
                bits[ch, (1 + r) * 2 + 1] = (byte)(v & 255);
            }
            wid[ch] = (byte)(w + 1);
        }
        using (BinaryWriter bw = new BinaryWriter(File.Create(outp)))
        {
            bw.Write(new byte[] { (byte)'W', (byte)'F', (byte)'N', (byte)'1', (byte)h, (byte)asc, 0, 0, 2 });
            for (int c = 0; c < 256; c++)
            {
                bw.Write(wid[c]);
                for (int k = 0; k < h * 2; k++) bw.Write(bits[c, k]);
            }
        }
    }
}

public static class Gen
{
    public static void Run(string disk, string wrldbmp)
    {
        string ic = Path.Combine(disk, "WRLD\\ICONS"), sy = Path.Combine(disk, "WRLD\\SYSTEM"), wp = Path.Combine(disk, "WRLD\\WALLPAPR");
        Directory.CreateDirectory(ic); Directory.CreateDirectory(sy); Directory.CreateDirectory(wp);
        var icons = new Dictionary<string, Func<Img>> {
            {"APP", Icons.App}, {"GROUP", Icons.Group}, {"PROGMAN", Icons.Progman}, {"WINFILE", Icons.Winfile},
            {"CONTROL", Icons.Control}, {"NOTEPAD", Icons.Notepad}, {"PAINT", Icons.Paint}, {"CHARMAP", Icons.Charmap},
            {"CLOCK", Icons.Clock}, {"CALENDAR", Icons.Calendar}, {"SOL", Icons.Sol}, {"WINMINE", Icons.Mine},
            {"REVERSI", Icons.Reversi}, {"HANGMAN", Icons.Hangman}, {"WOLF3D", Icons.Wolf}, {"DOS", Icons.Dos},
            {"DOSAPP", Icons.DosApp}, {"TC", Icons.Tc}, {"SYSINFO", Icons.Sysinfo}, {"README", Icons.Readme},
            {"TASKMAN", Icons.Taskman}, {"QUESTION", Icons.Question}, {"EXCLAM", Icons.Exclam}, {"INFO", Icons.Info},
            {"STOP", Icons.Stop}, {"CPCOLOR", Icons.CpColor}, {"CPFONTS", Icons.CpFonts}, {"CPMOUSE", Icons.CpMouse},
            {"CPDESK", Icons.CpDesk}, {"CPKEYB", Icons.CpKeyb}, {"CPDATE", Icons.CpDate}, {"CPSOUND", Icons.CpSound},
            {"CPPORTS", Icons.CpPorts}, {"SETUP", Icons.Setup}, {"CLIPBRD", Icons.Clipbrd}, {"MUSIC", Icons.Music}, {"SOUNDREC", Icons.SoundRec}, {"MPLAYER", Icons.MPlayer}
        };
        foreach (var kv in icons) kv.Value().Save(Path.Combine(ic, kv.Key + ".BMP"), true);
        Small.Folder(false).Save(Path.Combine(sy, "FOLDER.BMP"), true);
        Small.Folder(true).Save(Path.Combine(sy, "FOLDOPEN.BMP"), true);
        Small.Drive().Save(Path.Combine(sy, "DRIVE.BMP"), true);
        Small.Floppy().Save(Path.Combine(sy, "FLOPPY.BMP"), true);
        Small.File(0).Save(Path.Combine(sy, "FILE.BMP"), true);
        Small.File(1).Save(Path.Combine(sy, "EXEFILE.BMP"), true);
        Small.File(2).Save(Path.Combine(sy, "DOCFILE.BMP"), true);
        Small.UpDir().Save(Path.Combine(sy, "UPDIR.BMP"), true);
        Wall.Bricks().Save(Path.Combine(wp, "BRICKS.BMP"), false);
        Wall.Stars().Save(Path.Combine(wp, "STARS.BMP"), false);
        Wall.Waves().Save(Path.Combine(wp, "WAVES.BMP"), false);
        Wall.Checkers().Save(Path.Combine(wp, "CHECKERS.BMP"), false);
        Wall.Leaves().Save(Path.Combine(wp, "LEAVES.BMP"), false);
        Wall.Castle().Save(Path.Combine(wp, "CASTLE.BMP"), false);
        Wall.Argyle().Save(Path.Combine(wp, "ARGYLE.BMP"), false);
        Photo.Boot(wrldbmp, Path.Combine(disk, "WRLD\\BOOT.BMP"));
        Photo.Vga(wrldbmp, Path.Combine(wp, "WRLDLOGO.BMP"), 288, 216);
        Photo.Vga(wrldbmp, Path.Combine(sy, "LOGO.BMP"), 92, 69);
        // preview sheet of all icons for checking
        Img sheet = new Img(8 * 40, ((icons.Count + 7) / 8) * 40);
        sheet.Fill(0, 0, sheet.W, sheet.H, 7);
        int n = 0;
        foreach (var kv in icons)
        {
            Img a = kv.Value();
            int ox = (n % 8) * 40 + 4, oy = (n / 8) * 40 + 4;
            for (int yy = 0; yy < 32; yy++) for (int xx = 0; xx < 32; xx++) { int c = a.Get(xx, yy); if (c != 255) sheet.Px(ox + xx, oy + yy, c); }
            n++;
        }
        sheet.Save(Path.Combine(disk, "..\\BUILD\\ICONSHEET.BMP"), false);
    }
}
