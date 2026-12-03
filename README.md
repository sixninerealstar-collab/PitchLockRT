# PitchLock RT — Real-time Auto-Tune VST3 (JUCE / C++)

ปลั๊กอินแก้พิทช์เสียงร้องแบบเรียลไทม์ สำหรับ FL Studio (VST3, Windows x64)

## วิธี build (เลือก 1 ทาง)

**ทาง A — เครื่อง Windows ของคุณ**
1. ติดตั้ง Visual Studio 2022 (Desktop development with C++), CMake, Git, Inno Setup 6
2. ดับเบิลคลิก `build_windows.bat`
3. ได้ไฟล์ติดตั้งที่ `dist\PitchLockRT_Setup_1.0.0.exe`

**ทาง B — ไม่ต้องลงอะไรเลย (GitHub Actions)**
1. อัปโหลดโฟลเดอร์นี้ขึ้น GitHub repo ของคุณ (branch `main`)
2. แท็บ Actions → build-windows-installer → Run workflow
3. โหลด `PitchLockRT-Setup` จาก Artifacts

## ใช้ใน FL Studio
ติดตั้งแล้ว: Options → Manage plugins → Find installed plugins → ใส่ปลั๊กอินบน Mixer insert ของแทร็กเสียงร้อง
- ฟังก์ชัน MIDI (Target Notes / Learn Scale / MIDI Control) ต้องส่ง MIDI เข้าปลั๊กอิน: ที่ปุ่มเฟือง (Wrapper settings) → Processing/MIDI → ตั้ง MIDI input port แล้วส่งจาก Piano roll/คีย์บอร์ด
- ปลั๊กอินรายงาน latency ให้โฮสต์อัตโนมัติ (~12 ms) FL ชดเชยให้

## MIDI CC (เปิดปุ่ม MIDI Control)
CC20 Retune Speed · CC21 Flex-Tune · CC22 Humanize · CC23 Natural Vibrato · CC24 Tracking · CC25 Transpose · CC26 Detune

## โครงสร้างโค้ด
- `Source/PitchDetector.h` — YIN pitch detection
- `Source/PitchShifter.h` — pitch shifter แบบ period-aligned (PSOLA-like), มี `tools/dsp_test.cpp` ทดสอบแยกได้โดยไม่ต้องมี JUCE
- `Source/PluginProcessor.*` — พารามิเตอร์ ตรรกะโน้ต/สเกล/Retune/Flex/Humanize/Vibrato/MIDI
- `Source/PluginEditor.*` — หน้าตาปลั๊กอิน (ตามพรีวิว)
- `installer/installer.iss` — สคริปต์ Inno Setup ติดตั้งลง `C:\Program Files\Common Files\VST3`

## ข้อจำกัดของเวอร์ชันแรก
- Throat Length / Formant Amount เป็นการประมาณด้วย tone tilt ยังไม่ใช่ formant shifting จริง (ต้องใช้ spectral envelope เป็นขั้นต่อไป)
- ตรวจจับพิทช์แบบ monophonic (เสียงร้องเดี่ยว) เท่านั้น
- ยังไม่ได้ทดสอบบน FL Studio จริง ควรทดสอบแล้วแจ้งผลกลับมาเพื่อปรับจูน
