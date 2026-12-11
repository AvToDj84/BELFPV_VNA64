from PIL import Image
import sys
n=sys.argv[2:]
im=Image.new('RGB',(330*4-10,490*((len(n)+3)//4)-10),'white')
for i,x in enumerate(n): im.paste(Image.open(x+'.ppm'),((i%4)*330,(i//4)*490))
im.save(sys.argv[1])
