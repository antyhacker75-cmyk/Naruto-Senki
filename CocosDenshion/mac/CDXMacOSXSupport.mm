/*
 Copyright (c) 2010 Steve Oldmeadow
 
 Permission is hereby granted, free of charge, to any person obtaining a copy
 of this software and associated documentation files (the "Software"), to deal
 in the Software without restriction, including without limitation the rights
 to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
 copies of the Software, and to permit persons to whom the Software is
 furnished to do so, subject to the following conditions:
 
 The above copyright notice and this permission notice shall be included in
 all copies or substantial portions of the Software.
 
 THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
 IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
 FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
 AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
 LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
 OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN
 THE SOFTWARE.
 
 $Id$
 */

#import <Availability.h>
#ifdef __IPHONE_OS_VERSION_MAX_ALLOWED
#elif defined(__MAC_OS_X_VERSION_MAX_ALLOWED)

#import "CDXMacOSXSupport.h"
#import <AudioToolbox/AudioToolbox.h>

/// 把整段声音解码成 WAV。系统的播放器播不了较短的 ogg（选人音乐、载入音乐），解码后就可以。
static NSData *CDXDecodeToWav(NSURL *url) {
	ExtAudioFileRef file = NULL;
	if (!url || ExtAudioFileOpenURL((CFURLRef)url, &file) != noErr) return nil;

	AudioStreamBasicDescription source = {}, pcm = {};
	UInt32 size = sizeof(source);
	ExtAudioFileGetProperty(file, kExtAudioFileProperty_FileDataFormat, &size, &source);
	pcm.mSampleRate = source.mSampleRate;
	pcm.mFormatID = kAudioFormatLinearPCM;
	pcm.mFormatFlags = kAudioFormatFlagIsSignedInteger | kAudioFormatFlagIsPacked;
	pcm.mChannelsPerFrame = source.mChannelsPerFrame > 1 ? 2 : 1;
	pcm.mBitsPerChannel = 16;
	pcm.mFramesPerPacket = 1;
	pcm.mBytesPerFrame = pcm.mBytesPerPacket = pcm.mChannelsPerFrame * 2;

	NSMutableData *wav = [NSMutableData dataWithLength:44];
	if (ExtAudioFileSetProperty(file, kExtAudioFileProperty_ClientDataFormat, sizeof(pcm), &pcm) == noErr) {
		char block[32768];
		while (true) {
			UInt32 frames = sizeof(block) / pcm.mBytesPerFrame;
			AudioBufferList list = {1, {{pcm.mChannelsPerFrame, sizeof(block), block}}};
			if (ExtAudioFileRead(file, &frames, &list) != noErr || frames == 0) break;
			[wav appendBytes:block length:frames * pcm.mBytesPerFrame];
		}
	}
	ExtAudioFileDispose(file);
	if (wav.length <= 44) return nil;

	struct {
		char riff[4]; UInt32 riffSize; char wave[4]; char fmt[4]; UInt32 fmtSize; UInt16 format, channels;
		UInt32 sampleRate, byteRate; UInt16 blockAlign, bits; char data[4]; UInt32 dataSize;
	} header = {{'R','I','F','F'}, (UInt32)wav.length - 8, {'W','A','V','E'}, {'f','m','t',' '}, 16, 1, (UInt16)pcm.mChannelsPerFrame,
		(UInt32)pcm.mSampleRate, (UInt32)pcm.mSampleRate * pcm.mBytesPerFrame, (UInt16)pcm.mBytesPerFrame, 16, {'d','a','t','a'}, (UInt32)wav.length - 44};
	static_assert(sizeof(header) == 44, "WAV 文件头必须是 44 字节");
	[wav replaceBytesInRange:NSMakeRange(0, 44) withBytes:&header];
	return wav;
}
#import "SimpleAudioEngine.h"
#import "CocosDenshion.h"

NSString * const AVAudioSessionCategoryAmbient = @"AVAudioSessionCategoryAmbient";
NSString *const AVAudioSessionCategorySoloAmbient = @"AVAudioSessionCategorySoloAmbient";
NSString *const AVAudioSessionCategoryPlayback = @"AVAudioSessionCategoryPlayback";
NSString *const AVAudioSessionCategoryRecord = @"AVAudioSessionCategoryRecord";
NSString *const AVAudioSessionCategoryPlayAndRecord = @"AVAudioSessionCategoryPlayAndRecord";
NSString *const AVAudioSessionCategoryAudioProcessing = @"AVAudioSessionCategoryAudioProcessing";

#ifdef AudioSessionGetProperty
#undef AudioSessionGetProperty
#endif

OSStatus AudioSessionGetProperty(UInt32 inID, UInt32 *ioDataSize, void *outData) {
	//TODO: set outData appropriately
	return 0;
}    

@implementation AVAudioPlayer

@synthesize delegate, numberOfChannels, pan, deviceCurrentTime, url, data;

- (id)initWithContentsOfURL:(NSURL *)theUrl error:(NSError **)outError {
	if ((self = [super init])) {
		url = [theUrl retain];
		_player = [[NSSound alloc] initWithContentsOfURL:theUrl byReference:YES];
		if (_player != nil) {
			_player.delegate = self;
			CDLOG(@"Denshion::CDXMacOSXSupport - NSSound allocated for %@", theUrl);
		}	
	}
	return self;
}

- (id)initWithData:(NSData *)theData error:(NSError **)outError { 
	if ((self = [super init])) {
		_player = [[NSSound alloc] initWithData:theData];
		if (_player != nil) {
			_player.delegate = self;
			CDLOG(@"Denshion::CDXMacOSXSupport - NSSound allocated for %@", theData);
		}	
	}
	return self;
}


-(void) dealloc {
	_player.delegate = nil;
	[_player release];
	[url release];
	[super dealloc];
}	

- (void)sound:(NSSound *)sound didFinishPlaying:(BOOL)finished {
	if (self.delegate && [self.delegate respondsToSelector:@selector(audioPlayerDidFinishPlaying:successfully:)]) {
		[self.delegate audioPlayerDidFinishPlaying:self successfully:finished];
	}	
}	

- (BOOL)play {
	BOOL result;
	_paused = NO;
	result = [_player play];
	if (!result) {
		//May be paused, try resuming instead 
		result = [_player resume] || [_player isPlaying];
	}	
	if (!result && !_decoded) {
		_decoded = YES;
		NSData *wav = CDXDecodeToWav(url);
		NSSound *sound = wav ? [[NSSound alloc] initWithData:wav] : nil;
		if (sound) {
			sound.delegate = self;
			sound.volume = _player.volume;
			sound.loops = _player.loops;
			_player.delegate = nil;
			[_player release];
			_player = sound;
			result = [_player play];
		}
	}
	return result;
}	

-(void) pause {
	if ([_player pause])
		_paused = YES;
}	

-(void) stop {
	_paused = NO;
	[_player stop];
}	

-(BOOL) isPlaying {
	return !_paused && [_player isPlaying]; // NSSound 暂停时也说自己在播放
}	

-(void) setVolume:(float) vol {
	[_player setVolume:vol];
}

-(float) volume {
	return [_player volume];
}	

-(void) setNumberOfLoops:(NSInteger) nOfLoops {
	if (nOfLoops < 0) {
		[_player setLoops:YES];
	} else {
		[_player setLoops:NO];
	}	
}	

-(NSInteger) numberOfLoops {
	if (_player.loops) {
		return -1;
	} else {
		return 0;
	}	
}	

-(void) setCurrentTime:(NSTimeInterval) aCurrentTime {
	[_player setCurrentTime:aCurrentTime];
}

-(NSTimeInterval) currentTime {
	return [_player currentTime];
}

-(NSTimeInterval) duration {
	return [_player duration];
}

#pragma mark unsupported
- (BOOL)prepareToPlay {
	return YES;
}	
-(BOOL)playAtTime:(NSTimeInterval)time {
	return YES;
}	
-(void) setMeteringEnabled:(BOOL) enabled {
}	
-(BOOL) isMeteringEnabled {
	return NO;
}	
- (void)updateMeters{}
- (float)peakPowerForChannel:(NSUInteger)channelNumber{return 0.0f;} 
- (float)averagePowerForChannel:(NSUInteger)channelNumber{return 0.0f;}
@end

/**
 A "do nothing" implementation - AVAudioSession is not really relevant to Mac OS X.
 */
@implementation AVAudioSession
@synthesize delegate, category, preferredHardwareSampleRate, preferredIOBufferDuration;
@synthesize inputIsAvailable, currentHardwareSampleRate, currentHardwareInputNumberOfChannels, currentHardwareOutputNumberOfChannels;

+ (id)sharedInstance {
	return nil;
}	

- (BOOL)setActive:(BOOL)beActive error:(NSError**)outError {return YES;}
- (BOOL)setActive:(BOOL)beActive withFlags:(NSInteger)flags error:(NSError**)outError {return YES;}
- (BOOL)setCategory:(NSString*)theCategory error:(NSError**)outError {return YES;}
- (BOOL)setPreferredHardwareSampleRate:(double)sampleRate error:(NSError**)outError {return YES;}
- (BOOL)setPreferredIOBufferDuration:(NSTimeInterval)duration error:(NSError**)outError {return YES;}

@end
#endif