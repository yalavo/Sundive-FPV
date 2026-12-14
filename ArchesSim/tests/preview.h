// Render the same GPU frame and vector HUD into a private offscreen buffer.
static int renderPreviews(NSString *dir){
  gpu::d=MTLCreateSystemDefaultDevice();
  if(!gpu::d)return 9;
  gpu::load(NSBundle.mainBundle.resourcePath,collision::build,^(int){});
  Session s;s.loading=12;s.fps=60;
  auto photo=background();if(!photo)return 8;
  auto save=[&](NSString *name){
   @autoreleasepool{
     int w=1440,h=810;
     auto c=s.g.sample().cam;
     gpu::check(gpu::encode(c,c,0,.0167,w,s.prefs.degrees(),false));
     auto cs=CGColorSpaceCreateWithName(kCGColorSpaceSRGB);
     auto ctx=CGBitmapContextCreate(gpu::targets.pixels.contents,w,h,8,w*4,cs,kCGImageAlphaPremultipliedFirst|kCGBitmapByteOrder32Little);
     CGContextTranslateCTM(ctx,0,h);CGContextScaleCTM(ctx,1,-1);
     [NSGraphicsContext saveGraphicsState];
     NSGraphicsContext.currentContext=[NSGraphicsContext graphicsContextWithCGContext:ctx flipped:YES];
     ui::draw(s,photo,NSMakeSize(w,h));
     rx::render(s,NSMakeSize(w,h));
     [NSGraphicsContext restoreGraphicsState];CGContextFlush(ctx);
     CGContextRelease(ctx);CGColorSpaceRelease(cs);
     gpu::save(gpu::targets.pixels.contents,w,h,[dir stringByAppendingPathComponent:name]);
   }
  };
  save(@"Home.jpg");
  s.page=ui::Help;save(@"Controls.jpg");
  s.page=ui::Radio;s.choice=1;save(@"Connect.jpg");
  rx::tx.list.push_back({"DJI FPV Remote Controller 3   /   模拟输入","test",
     {{297,-660,660,"X"},{396,-660,660,"Y"},{-132,-660,660,"Z"},{-198,-660,660,"Rx"},{0,-660,660,"Ry"},{0,0,1,"B7"}}});
  auto &tx=rx::tx;
  tx.open();save(@"Map.jpg");
  auto &axes=tx.list.front().channels;
  axes[0].raw=axes[1].raw=0;axes[2].raw=-660;axes[3].raw=660;
  tx.calibrating=true;tx.wizard.step=4;save(@"Wizard.jpg");s.choice=0;
  tx.calibrating=false;tx.assigned=tx.selected;tx.active=tx.draft;
  s.page=ui::Flight;s.rc=s.angle=true;s.g.start(game::Free);
  axes[3].raw=0;tx.poll();
  axes[2].raw=-55;axes[1].raw=355;
  for(int i=0;i<240;++i)s.g.tick(tx.poll());
  axes[0].raw=181;axes[3].raw=-136;
  for(int i=0;i<20;++i)s.g.tick(tx.poll());
  s.tell(@"美国手   /   模拟输入");save(@"Mode2.jpg");
  s.rc=s.angle=false;s.toastTime=0;tx=rx::Control{};
  s.page=ui::Flight;s.g.start(game::Free);save(@"Launch.jpg");
  sim::Input w;w.forward=1;
  for(int i=0;i<335;i++)s.g.tick(w);
  save(@"Flight.jpg");
  s.g.start(game::Race);save(@"Race.jpg");
  for(int i=0;i<731;i++)s.g.tick(w);
  save(@"Turn.jpg");
  s.page=ui::Pause;save(@"Pause.jpg");
  s.page=ui::SettingsPage;s.back=ui::Pause;save(@"Settings.jpg");
  s.page=ui::Flight;s.g.start(game::Film);s.g.film=80.9;save(@"Film.jpg");
  fprintf(stderr,"Rendered menu, HUD, race and settings to %s\n",dir.fileSystemRepresentation);
  return 0;
}
